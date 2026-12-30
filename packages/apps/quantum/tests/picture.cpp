// Draws a scene of Quantum in memory, with real sessions and without a window, and saves pictures of moments in time.
// Usage: quantum-picture SCENE.qml OUT_PREFIX seconds...     SCALE=2, DARK=1, PLAY=name of what the user does, SIZE=860x560,
// NOFINISH=1: do not wait for the graphics card, as a real window does not
// The scene is an Item with implicitWidth and implicitHeight. Before each frame its at(t) plays the user, with `stage`.
#include "../../common/Desk.hpp"
#include "../src/Prepare.hpp"

#include <QElapsedTimer>
#include <QGuiApplication>
#include <QOffscreenSurface>
#include <QOpenGLContext>
#include <QOpenGLFramebufferObject>
#include <QOpenGLFunctions>
#include <QQmlComponent>
#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickGraphicsDevice>
#include <QQuickItem>
#include <QQuickRenderControl>
#include <QQuickRenderTarget>
#include <QQuickWindow>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <iostream>
#include <private/qguiapplication_p.h>
#ifdef Q_OS_MACOS
#include <objc/message.h>
#endif

class Stage : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString play MEMBER play CONSTANT)
  public:
    QString       play   = qEnvironmentVariable("PLAY");
    QQuickWindow* window = nullptr;
    Host*         host   = nullptr;
    QPointF       at;
    Qt::MouseButtons down;
    Q_INVOKABLE void keys(const QString& key, const QString& text = {}) { // “⌘T”
        const QKeyCombination k = QKeySequence(host->keys(key))[0];
        for (const auto type : {QEvent::KeyPress, QEvent::KeyRelease}) {
            if (type == QEvent::KeyPress && QGuiApplicationPrivate::instance()->shortcutMap.tryShortcut(std::make_unique<QKeyEvent>(QEvent::ShortcutOverride, k.key(), k.keyboardModifiers(), text).get()))
                continue;
            QKeyEvent e(type, k.key(), k.keyboardModifiers(), text);
            QCoreApplication::sendEvent(window, &e);
        }
    }
    Q_INVOKABLE void type(const QString& text) {
        for (const QChar c : text)
            keys(c == '\n' ? QString(u'↩') : QString(c.toUpper()), c == '\n' ? QString('\r') : QString(c));
    }
    Q_INVOKABLE void mouse(const QString& what, double x, double y, int with = 0, int button = Qt::LeftButton) {
        const auto type = what == "press" ? QEvent::MouseButtonPress : what == "release" ? QEvent::MouseButtonRelease : what == "double" ? QEvent::MouseButtonDblClick : QEvent::MouseMove;
        const auto which = type == QEvent::MouseMove ? Qt::NoButton : Qt::MouseButton(button);
        at               = {x, y};
        type == QEvent::MouseButtonRelease ? down &= ~which : down |= which;
        QMouseEvent e(type, at, at, at, which, down, Qt::KeyboardModifiers(with));
        e.setTimestamp(quint64(clock.elapsed()) + 1);
        QCoreApplication::sendEvent(window, &e);
    }
    Q_INVOKABLE void click(double x, double y, int with = 0, int button = Qt::LeftButton) { mouse("press", x, y, with, button); mouse("release", x, y, with, button); }
    Q_INVOKABLE void wheel(double x, double y, int pixels, int phase = Qt::ScrollUpdate) {
        QWheelEvent e({x, y}, {x, y}, {0, pixels}, {0, pixels * 2}, Qt::NoButton, Qt::NoModifier, Qt::ScrollPhase(phase), false, Qt::MouseEventNotSynthesized);
        e.setTimestamp(quint64(clock.elapsed()) + 1);
        QCoreApplication::sendEvent(window, &e);
    }
    Q_INVOKABLE void say(const QString& what) { std::cout << qPrintable(what) << std::endl; }
    QElapsedTimer clock;
};

int main(int argc, char** argv) {
    QSurfaceFormat form;
    form.setRenderableType(QSurfaceFormat::OpenGL);
    form.setVersion(4, 1);
    form.setProfile(QSurfaceFormat::CoreProfile);
    form.setDepthBufferSize(24);
    form.setStencilBufferSize(8);
    QSurfaceFormat::setDefaultFormat(form);
    QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);
    qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
    QGuiApplication app(argc, argv);
    QCoreApplication::setOrganizationName("dynos-test");
    QCoreApplication::setApplicationName("quantum-picture");
#ifdef Q_OS_MACOS                                         // no icon in the Dock of this computer
    const id me = reinterpret_cast<id (*)(Class, SEL)>(objc_msgSend)(objc_getClass("NSApplication"), sel_registerName("sharedApplication"));
    reinterpret_cast<void (*)(id, SEL, long)>(objc_msgSend)(me, sel_registerName("setActivationPolicy:"), 2);
#endif
    const double         scale = qEnvironmentVariable("SCALE", "2").toDouble();
    const QStringList    words = app.arguments();
    std::vector<double>  times;
    for (int i = 3; i < words.size() && !words[i].startsWith("--"); ++i)
        times.push_back(words[i].toDouble());

    QTemporaryDir folder;                                 // its settings are new each time, and not those of the user
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, folder.path());
    {
        QFile look(folder.filePath("look.json"));
        (void)look.open(QIODevice::WriteOnly);
        look.write(qEnvironmentVariableIntValue("DARK") ? "{\"dark\":true}" : "{\"dark\":false}");
    }
    QOpenGLContext context;
    context.setFormat(form);
    context.create();
    QOffscreenSurface surface;
    surface.setFormat(context.format());
    surface.create();
    context.makeCurrent(&surface);

    Desk                desk(folder.filePath("look.json"));
    Stage               stage;
    QQuickRenderControl control;
    QQuickWindow        window(&control);
    QQmlEngine          engine;
    int                 wrong = 0;
    QObject::connect(&engine, &QQmlEngine::warnings, [&](const QList<QQmlError>& all) { for (const auto& e : all) std::cout << "WARNING " << qPrintable(e.toString()) << std::endl, ++wrong; });
    stage.window = &window;
    stage.clock.start();
    engine.rootContext()->setContextProperty("desk", &desk);
    engine.rootContext()->setContextProperty("stage", &stage);
    prepare(engine, Asked{});
    stage.host = engine.rootContext()->contextProperty("host").value<Host*>();
    QQmlComponent component(&engine, QUrl::fromLocalFile(QFileInfo(words[1]).absoluteFilePath()));
    auto*         item = qobject_cast<QQuickItem*>(component.create());
    if (!item)
        return std::cout << qPrintable(component.errorString()), 1;
    const QStringList asked = qEnvironmentVariable("SIZE").split('x');
    const QSizeF      size  = asked.size() == 2 ? QSizeF(asked[0].toDouble(), asked[1].toDouble()) : QSizeF(item->implicitWidth(), item->implicitHeight());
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
    QGuiApplicationPrivate::focus_window = &window;       // it has the keyboard, although nobody sees it
    QFocusEvent focus(QEvent::FocusIn);
    QCoreApplication::sendEvent(&window, &focus);

    QElapsedTimer clock;
    clock.start();
    std::vector<QImage> taken;
    size_t next = 0;
    double worst = 0, all = 0, window_ = 0;
    const bool finish = !qEnvironmentVariableIsSet("NOFINISH");
    int    frames = 0;
    QTimer tick;
    QObject::connect(&tick, &QTimer::timeout, [&] {
        const double t = double(clock.elapsed()) / 1000;
        QMetaObject::invokeMethod(item, "at", Q_ARG(QVariant, t));
        QElapsedTimer cost;
        cost.start();
        context.makeCurrent(&surface);
        control.polishItems();
        control.beginFrame();
        control.sync();
        const double mine = double(cost.nsecsElapsed()) / 1e6; // what the thread with the shells pays in a real window
        control.render();
        control.endFrame();
        if (finish)
            context.functions()->glFinish();              // what the graphics card does counts too
        const double ms = double(cost.nsecsElapsed()) / 1e6;
        if (++frames > 10) {
            worst = std::max(worst, ms);
            all += ms;
            window_ += mine;
        }
        if (next < times.size() && t >= times[next]) {
            taken.push_back(board.toImage(false));        // writing takes long: at the end
            if (++next == times.size()) {
                for (size_t i = 0; i < taken.size(); ++i)
                    taken[i].save(words[2] + QString("-%1.png").arg(times[i], 0, 'f', 2));
                std::cout << frames << " frames, " << all / std::max(1, frames - 10) << " ms each on average, of that " << window_ / std::max(1, frames - 10) << " in the thread of the window, " << worst << " ms the longest" << std::endl;
                app.exit(wrong ? 1 : 0);
            }
        }
    });
    tick.start(16);
    const int code = app.exec();
    QGuiApplicationPrivate::focus_window = nullptr;
    delete item;
    return code;
}
#include "picture.moc"
