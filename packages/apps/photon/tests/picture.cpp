// Draws Photon in memory, with pretended films and without a window, and saves pictures of moments in time, to look at.
// Usage: photon-picture SCENE.qml OUT_PREFIX seconds...     PLAY=what the user does, SIZE=960x600, SCALE=2, DARK=1,
// DRAG=x,y,x2: from 2 s on the mouse holds this point and goes to and fro to x2, and the time that each picture took is told;
// CALM=1: reduced physics, SOLID=1: no glass, PLAIN=1: films of one colour, SCENERY=picture.jpg: what the films show, WALL=picture.jpg: lies behind the rounded window
#include "../../common/Desk.hpp"
#include "Cutter.hpp"
#include "Ground.hpp"
#include "Queue.hpp"
#include "Types.hpp"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLTimerQuery>
#include <QPainter>
#include <QOpenGLFunctions>
#include <QMouseEvent>
#include <QPainterPath>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickGraphicsDevice>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickRenderTarget>
#include <QQuickWindow>
#include <QSettings>
#include <QThread>
#include <QTimer>
#include <algorithm>
#include <cmath>
#include <memory>
#include <iostream>
#include <private/qguiapplication_p.h>
#ifdef Q_OS_MACOS
#include <objc/message.h>
#endif

class Stage : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString play MEMBER play CONSTANT)
    Q_PROPERTY(QString home MEMBER home CONSTANT)
  public:
    QString          play = qEnvironmentVariable("PLAY"), home;
    QQuickWindow*    window = nullptr;
    Qt::MouseButtons down;
    QElapsedTimer    clock;
    Q_INVOKABLE void mouse(const QString& what, double x, double y) {
        const auto type  = what == "press" ? QEvent::MouseButtonPress : what == "release" ? QEvent::MouseButtonRelease : QEvent::MouseMove;
        const auto which = type == QEvent::MouseMove ? Qt::NoButton : Qt::LeftButton;
        type == QEvent::MouseButtonRelease ? down &= ~which : down |= which;
        QMouseEvent e(type, QPointF(x, y), QPointF(x, y), QPointF(x, y), which, down, Qt::NoModifier);
        e.setTimestamp(quint64(clock.elapsed()) + 1);
        QCoreApplication::sendEvent(window, &e);
    }
    Q_INVOKABLE void click(double x, double y) { mouse("move", x, y), mouse("press", x, y), mouse("release", x, y); }
    Q_INVOKABLE void say(const QString& what) { std::cout << qPrintable(what) << std::endl; }
};

int main(int argc, char** argv) {
    Ground ground;                                             // nothing of this computer is touched
    qputenv("CFFIXED_USER_HOME", ground.home.path().toUtf8());
    if (const auto s = qEnvironmentVariable("SCENERY"); !s.isEmpty())
        Pretend::scenery = s, qputenv("PHOTON_SCENERY", s.toUtf8());
    Pretend::plain   = qEnvironmentVariableIsSet("PLAIN");
    // A few films. What is in them, they say themselves; see Pretend.hpp.
    const QByteArray two = R"({"id":2,"type":"audio","codec":"ac3","lang":"fra","title":"Commentary","selected":false,"demux-channel-count":6,"demux-samplerate":48000},{"id":1,"type":"sub","codec":"subrip","lang":"eng","selected":true},{"id":2,"type":"sub","codec":"ass","lang":"deu","title":"Full","selected":false}],)";
    ground.film("Movies/The Quiet Coast.mp4", R"({"length":94,"wide":1920,"high":1080,"rate":25,"tracks":[{"id":1,"type":"video","codec":"hevc","selected":true,"demux-w":1920,"demux-h":1080,"demux-fps":25},{"id":1,"type":"audio","codec":"aac","lang":"eng","selected":true,"demux-channel-count":2,"demux-samplerate":48000},)" + two + R"("chapters":[{"title":"Before Sunrise","time":0},{"title":"The Ridge","time":18},{"title":"Haze over the Valley","time":37.5},{"title":"First Light","time":61},{"title":"Homeward","time":80}]})");
    ground.film("Movies/Harbour at Night.mkv", R"({"length":5421,"wide":1920,"high":804})");
    ground.film("Movies/Tide Table.mov", R"({"length":312})");
    ground.film("Movies/Low Sun.webm", R"({"length":1284})");
    ground.film("Movies/Field Recording.flac", R"({"length":733,"wide":0})");
    ground.film("Music/Field Recording.flac", R"({"length":183,"wide":0,"tracks":[{"id":1,"type":"audio","codec":"flac","selected":true,"demux-channel-count":2,"demux-samplerate":96000}],"metadata":{"title":"Rain on a Tin Roof","artist":"Field Recording","album":"Weather"}})");
    ground.write("Movies/empty.mp4", "");
    if (qEnvironmentVariable("PLAY") == "welcome") {
        Memory seen;
        for (const auto& [name, at, length] : {std::tuple{"Field Recording.flac", 0., 733.}, {"Low Sun.webm", 610., 1284.}, {"Tide Table.mov", 0., 312.}, {"Harbour at Night.mkv", 1960., 5421.}, {"The Quiet Coast.mp4", 42., 94.}})
            seen.keep(ground.home.filePath("Movies/") + name, {{"at", at}, {"length", length}, {"title", QFileInfo(name).completeBaseName()}, {"film", !QString(name).endsWith("flac")}}), QThread::msleep(2);
        seen.save();
    }
    QSurfaceFormat form;
    form.setRenderableType(QSurfaceFormat::OpenGL);
    form.setVersion(4, 1);
    form.setProfile(QSurfaceFormat::CoreProfile);
    form.setDepthBufferSize(24), form.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(form);
    Types::beforeQt();
    qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("dynos-test");
    QCoreApplication::setApplicationName("photon-picture");
#ifdef Q_OS_MACOS                                              // no icon in the Dock of this computer
    const id me = reinterpret_cast<id (*)(Class, SEL)>(objc_msgSend)(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
    reinterpret_cast<void (*)(id, SEL, long)>(objc_msgSend)(me, sel_registerName("setActivationPolicy:"), 2);
#endif
    const double        scale = qEnvironmentVariable("SCALE", "2").toDouble();
    const auto          words = app.arguments();
    std::vector<double> times;
    for (int i = 3; i < words.size(); ++i)
        times.push_back(words[i].toDouble());
    if (times.empty())
        return std::cout << "photon-picture SCENE.qml OUT_PREFIX seconds..." << std::endl, 2;

    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, ground.home.filePath(".config"));
    const auto look = ground.write("look.json", QStringLiteral(R"({"dark":%1,"solid":%3,"amount":%2})").arg(qEnvironmentVariableIntValue("DARK") ? "true" : "false").arg(qEnvironmentVariableIntValue("CALM") ? 0 : 1).arg(qEnvironmentVariableIntValue("SOLID") ? "true" : "false").toUtf8());

    QOpenGLContext context;
    context.setFormat(form), context.create();
    QOffscreenSurface surface;
    surface.setFormat(context.format()), surface.create();
    context.makeCurrent(&surface);

    Desk                desk(look);
    Stage               stage;
    QQuickRenderControl control;
    QQuickWindow        window(&control);
    int                 wrong = 0;
    QQmlEngine          engine;
    QObject::connect(&engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& all) { for (const auto& e : all) std::cout << "WARNING " << qPrintable(e.toString().section('/', -2)) << std::endl, ++wrong; });
    stage.window = &window, stage.home = ground.home.path();
    stage.clock.start();
    engine.rootContext()->setContextProperty("desk", &desk);
    engine.rootContext()->setContextProperty("stage", &stage);
    const auto folder = QFileInfo(words[1]).absolutePath();
    auto*      photon = Types::add(engine, QDir(folder).absoluteFilePath("../apps/photon"));
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFileInfo(words[1]).absoluteFilePath()));
    auto*         item = qobject_cast<QQuickItem*>(component.create());
    if (!item)
        return std::cout << qPrintable(component.errorString()), 1;
    const auto   asked = qEnvironmentVariable("SIZE").split('x');
    const QSizeF size  = asked.size() == 2 ? QSizeF(asked[0].toDouble(), asked[1].toDouble()) : QSizeF(item->implicitWidth(), item->implicitHeight());
    window.setColor(Qt::transparent);
    window.setGeometry(0, 0, int(size.width()), int(size.height()));
    window.contentItem()->setSize(size);
    item->setParentItem(window.contentItem());
    item->setSize(size);
    window.setGraphicsDevice(QQuickGraphicsDevice::fromOpenGLContext(&context));
    control.initialize();
    const QSize              pixels = (size * scale).toSize();
    QOpenGLFramebufferObject board(pixels, QOpenGLFramebufferObject::CombinedDepthStencil);
    auto                     target = QQuickRenderTarget::fromOpenGLTexture(board.texture(), pixels);
    target.setDevicePixelRatio(scale);
    target.setMirrorVertically(true);
    window.setRenderTarget(target);
    QGuiApplicationPrivate::focus_window = &window;            // it has the keyboard, although nobody sees it
    QFocusEvent focus(QEvent::FocusIn);
    QCoreApplication::sendEvent(&window, &focus);

    // As it stands on the desktop: rounded, on a wallpaper, with a shadow.
    const auto framed = [&](const QImage& picture) {
        const QImage wall = qEnvironmentVariableIsSet("WALL") ? QImage(qEnvironmentVariable("WALL")) : QImage();
        if (wall.isNull())
            return picture;
        const int  gap = int(44 * scale);
        QImage     all(picture.size() + QSize(2 * gap, 2 * gap), QImage::Format_RGB32);
        QPainter   p(&all);
        const auto part = wall.size().scaled(all.size(), Qt::KeepAspectRatioByExpanding);
        p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
        p.drawImage(QRect(QPoint((all.width() - part.width()) / 2, (all.height() - part.height()) / 2), part), wall);
        const QRectF here(QPointF(gap, gap), QSizeF(picture.size()));
        for (int i = 24; i > 0; --i) {                         // light that is missing: each ring a little less of it
            p.setPen(Qt::NoPen), p.setBrush(QColor(0, 0, 0, 5));
            p.drawRoundedRect(here.adjusted(-i * scale, -i * scale + 8 * scale, i * scale, i * scale + 8 * scale), (32 + i) * scale, (32 + i) * scale);
        }
        QPainterPath shape;
        shape.addRoundedRect(here, 32 * scale, 32 * scale);
        QBrush brush(picture);
        brush.setTransform(QTransform::fromTranslate(gap, gap));
        p.setBrush(brush);
        p.drawPath(shape);
        return all;
    };
    QElapsedTimer       clock;
    std::vector<QImage> taken;
    size_t              next = 0;
    bool                warm = false;                          // the first picture takes long: its time does not count
    QTimer              tick;
    const auto          drag = qEnvironmentVariable("DRAG").split(',');
    std::vector<double> took, part[4];                         // milliseconds for a picture: the mouse and the scene, sync, drawing, the graphics processor
    bool                measures = false;
    std::vector<double> card;                                  // how long the graphics processor worked, by its own clock
    std::unique_ptr<QOpenGLTimerQuery> timer;                  // one that was never created must not be destroyed
    if (drag.size() == 3)
        timer = std::make_unique<QOpenGLTimerQuery>(), measures = timer->create();
    bool                held = false;
    clock.start();
    QObject::connect(&tick, &QTimer::timeout, [&] {
        const double  t = warm ? double(clock.elapsed()) / 1000 : 0;
        QElapsedTimer one;
        one.start();
        if (drag.size() == 3 && t >= 2) {                      // x = middle + reach · −cos ωt: slow at the ends, as a hand
            const double  a = drag[0].toDouble(), b = drag[2].toDouble();
            const QPointF at(a + (b - a) * (1 - std::cos((t - 2) * 2.4)) / 2, drag[1].toDouble());
            QMouseEvent   e(held ? QEvent::MouseMove : QEvent::MouseButtonPress, at, at, at, held ? Qt::NoButton : Qt::LeftButton, Qt::LeftButton, Qt::NoModifier);
            QCoreApplication::sendEvent(&window, &e);
            held = true;
        }
        QMetaObject::invokeMethod(item, "at", Q_ARG(QVariant, t));
        double     before = 0;
        const auto stop   = [&](int i) {
            const double now = double(one.nsecsElapsed()) / 1e6;
            if (held)
                part[i].push_back(now - before);
            before = now;
        };
        context.makeCurrent(&surface);
        control.polishItems();
        stop(0);
        if (measures)
            timer->begin();
        control.beginFrame();
        control.sync();
        stop(1);
        control.render();
        control.endFrame();
        stop(2);
        if (measures)
            timer->end();
        context.functions()->glFinish();                       // what the graphics processor does counts too
        stop(3);
        if (measures && held)
            card.push_back(double(timer->waitForResult()) / 1e6);
        if (held)
            took.push_back(before);
        if (!std::exchange(warm, true))
            clock.restart();
        if (next < times.size() && t >= times[next]) {
            taken.push_back(board.toImage(false));             // writing takes long: at the end
            if (++next == times.size()) {
                for (size_t i = 0; i < taken.size(); ++i)
                    framed(taken[i]).save(words[2] + (taken.size() > 1 ? QStringLiteral("-%1.png").arg(times[i], 0, 'f', 2) : QStringLiteral(".png")));
                if (!took.empty()) {
                    std::sort(took.begin(), took.end());
                    printf("%zu pictures: 10 of 100 in %.1f ms, half in %.1f ms, 95 of 100 in %.1f ms, the slowest in %.1f ms\n", took.size(), took[took.size() / 10], took[took.size() / 2], took[took.size() * 95 / 100], took.back());
                    for (auto* all : {&part[0], &part[1], &part[2], &card})
                        std::sort(all->begin(), all->end());
                    const auto of = [](const std::vector<double>& all, int share) { return all.empty() ? 0. : all[all.size() * size_t(share) / 100]; };
                    printf("  half: scene %.1f, sync %.1f, drawing %.1f ms; graphics processor by its own clock: half in %.1f ms, 95 of 100 in %.1f ms\n", of(part[0], 50), of(part[1], 50), of(part[2], 50), of(card, 50), of(card, 95));
                }
                app.exit(wrong ? 1 : 0);
            }
        }
    });
    tick.start(16);
    const int code = app.exec();
    photon->queue()->stopAll();
    QGuiApplicationPrivate::focus_window = nullptr;
    delete item;
    return code;
}
#include "picture.moc"
