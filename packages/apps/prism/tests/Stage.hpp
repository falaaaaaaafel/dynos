// The whole app without a screen: its own QML with real files in a temporary home, played with keys and the mouse.
#pragma once
#include "../../common/Desk.hpp"
#include "../model/Prism.hpp"
#include "../model/Types.hpp"
#include "Paper.hpp"
#include "Try.hpp"

#include <QStyleHints>
#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QSurfaceFormat>
#include <QTemporaryDir>
#include <functional>

inline QTemporaryDir& home() { static QTemporaryDir h; return h; }

class NoPrinters : public Printers {                           // prints into a list
  public:
    QList<PrintJob> jobs;
    QByteArray      last;
    QList<PrinterFacts> all() override {
        PrinterFacts p;
        p.id = p.name = "Paper Mill";
        p.usual = p.bothSides = true;
        p.media  = {{"iso_a4_210x297mm", "A4", QSizeF(595.28, 841.89), 12}, {"na_letter_8.5x11in", "US Letter", QSizeF(612, 792), 12}};
        p.medium = "iso_a4_210x297mm";
        return {p};
    }
    void facts(PrinterFacts&) override {}
    int  print(const PrintJob& job, const QByteArray& pdf) override { jobs << job; last = pdf; return int(jobs.size()); }
};

class Stage {
  public:
    QStringList warnings;
    NoPrinters* printers = nullptr;

    Stage() {                                                  // before there is an application
        qputenv("HOME", home().path().toUtf8());
        qputenv("CFFIXED_USER_HOME", home().path().toUtf8());  // the Mac asks for the home folder in its own way
        if (glass()) {                                         // with the graphics card of a Mac, in windows that are never seen
            qputenv("QT_QPA_PLATFORM", "cocoa");
            qputenv("QSG_RHI_BACKEND", "opengl");              // the glass of the desktop is baked for this one
            qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
            qunsetenv("QT_QUICK_BACKEND");
            QSurfaceFormat f;
            f.setVersion(4, 1);
            f.setProfile(QSurfaceFormat::CoreProfile);
            QSurfaceFormat::setDefaultFormat(f);
        } else {
            qputenv("QT_QPA_PLATFORM", "offscreen");
            qputenv("QT_QUICK_BACKEND", "software");
        }
        qputenv("QT_LOGGING_RULES", "qt.qpa.fonts=false;kf.*=false");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home().path() + "/.config");
        for (const auto* name : {"Desktop", "Documents", "Downloads", "Pictures"}) QDir().mkpath(home().path() + '/' + name);
    }
    static bool glass() { return qEnvironmentVariableIsSet("PRISM_GLASS"); }
    void breathe() { if (glass() && window() && !window()->isExposed()) window()->grabWindow(); } // behind a locked screen nothing is drawn, and what moves stands still
    QString path(const QString& name) const { return home().path() + "/Documents/" + name; }
    QString put(const QString& name, const QByteArray& bytes) const { QFile f(path(name)); if (!f.open(QIODevice::WriteOnly) || f.write(bytes) != bytes.size()) return {}; return path(name); }

    // `given`: what the command line would say. The look is without glass, which nobody can draw here.
    void start(const QStringList& given, bool dark = false, bool calm = false, bool marks = false) {
        QGuiApplication::setOrganizationName("dynos");
        QGuiApplication::setApplicationName("prism");
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto at = home().path() + "/stage", look = home().path() + "/look.json";
        QFile      f(look);
        QVERIFY(f.open(QIODevice::WriteOnly));
        f.write(QStringLiteral(R"({"dark":%1,"solid":%3,"amount":%2})").arg(dark ? "true" : "false").arg(calm ? 0 : 1).arg(glass() ? "false" : "true").toUtf8());
        f.close();
        QDir().mkpath(at + "/apps");
        QFile::link(PRISM_SOURCE "/qml", at + "/apps/prism");
        QFile::link(DYNOS_SHELL, at + "/shell");
        stop();
        auto own  = std::make_unique<NoPrinters>();
        printers  = own.get();
        m_desk    = std::make_unique<Desk>(look);
        m_prism   = std::make_unique<Prism>(Prism::Homes{home().path() + "/data", home().path() + "/cache"}, [] { return std::optional<QByteArray>(QByteArray(32, 'k')); }, std::move(own));
        m_engine  = std::make_unique<QQmlApplicationEngine>();
        Types::add();
        QObject::connect(m_engine.get(), &QQmlEngine::warnings, m_engine.get(), [this](const QList<QQmlError>& all) { for (const auto& e : all) warnings << e.toString().section('/', -1); });
        m_engine->addImageProvider("prism", new Small);
        m_engine->rootContext()->setContextProperty("desk", m_desk.get());
        m_engine->rootContext()->setContextProperty("prism", m_prism.get());
        m_engine->rootContext()->setContextProperty("given", given);
        m_engine->rootContext()->setContextProperty("marks", marks);
        if (glass()) QCoreApplication::instance()->installEventFilter(&m_away);
        QGuiApplication::styleHints()->setTabFocusBehavior(Qt::TabFocusAllControls); // as on Linux
        m_engine->load(QUrl::fromLocalFile(at + "/apps/prism/Main.qml"));
        QVERIFY(!m_engine->rootObjects().isEmpty());
        for (auto* w : QGuiApplication::topLevelWindows()) w->requestActivate();
        QTest::qWait(50);
    }
    void open(const QStringList& given, bool dark = false) {   // and waits until it is there
        start(given, dark);
        QTRY_VERIFY_WITH_TIMEOUT(ask("space.folio !== null").toBool(), 10000);
        settle();
    }
    void settle() {                                            // until nothing moves: bars that open, pages that slide
        QString was;
        for (int same = 0, i = 0; same < 3 && i < 80; ++i) {
            breathe();
            QTest::qWait(40);
            const auto now = ask("(() => { const g = space.stage, p = g.mapToItem(null, 0, 0); return [p.x, p.y, g.width, g.height, g.zoom, g.above, g.glide.x, g.glide.y, g.glide.moving].join() })()").toString();
            same = now == was ? same + 1 : 0;
            was  = now;
        }
    }
    void   stop() { m_engine.reset(); m_prism.reset(); m_desk.reset(); printers = nullptr; }
    Prism& prism() { return *m_prism; }
    Folio* folio() { return ask("space.folio").value<Folio*>(); }
    QList<QQuickWindow*> windows() const {
        QList<QQuickWindow*> all;
        if (m_engine && !m_engine->rootObjects().isEmpty())
            for (const auto& w : m_engine->rootObjects().first()->property("windows").toList()) all << qobject_cast<QQuickWindow*>(w.value<QObject*>());
        return all;
    }
    QQuickWindow* window() const { return windows().value(0); }

    // Asks a window something in its own words: "space.folio.count".
    QVariant ask(const QString& what, QQuickWindow* w = nullptr) {
        auto*          of = w ? w : window();
        if (!of) return {};
        QQmlExpression e(qmlContext(of), of, what);
        const auto     v = e.evaluate();
        if (e.hasError()) warnings << e.error().toString();
        return v;
    }
    void run(const QString& id) { ask("space.run('" + id + "')"); QTest::qWait(30); breathe(); }
    QQuickItem* seek(const std::function<bool(QQuickItem*)>& right, QQuickItem* in = nullptr) const { // the uppermost visible item of which something is true
        in = in ? in : window()->contentItem();
        auto inside = in->childItems();
        std::stable_sort(inside.begin(), inside.end(), [](auto* a, auto* b) { return a->z() < b->z(); });
        for (auto it = inside.rbegin(); it != inside.rend(); ++it)
            if ((*it)->isVisible())
                if (auto* found = seek(right, *it)) return found;
        return right(in) ? in : nullptr;
    }
    static QPoint middle(const QQuickItem* i) { return i ? i->mapToScene({i->width() / 2, i->height() / 2}).toPoint() : QPoint(-1, -1); }
    QPoint word(const QString& text) const { return middle(seek([&](QQuickItem* i) { return i->inherits("QQuickText") && i->property("text").toString() == text; })); }
    QPoint button(const QString& hint) const { return middle(seek([&](QQuickItem* i) { return i->property("hint").toString() == hint && i->property("look").isValid(); })); }
    void click(const QPoint& at, Qt::MouseButton b = Qt::LeftButton, Qt::KeyboardModifiers mods = {}) { QTest::mouseMove(window(), at); QTest::mouseClick(window(), b, mods, at); QTest::qWait(60); }
    void click(const QString& text) {
        const auto place = [&] { const auto w = word(text); return w.x() < 0 ? button(text) : w; };
        auto       at    = place();
        for (int same = 0, i = 0; same < 2 && i < 80; ++i) {   // it may still be on its way, and what moves cannot be hit
            breathe();
            QTest::qWait(50);
            const auto now = place();
            same = now == at && now.x() >= 0 ? same + 1 : 0;
            at   = now;
        }
        QVERIFY2(at.x() >= 0, qPrintable("nowhere: " + text));
        click(at);
    }
    void pull(const QPoint& from, const QPoint& to, Qt::KeyboardModifiers mods = {}, int steps = 12) { // with the left button
        QTest::mouseMove(window(), from);
        QTest::mousePress(window(), Qt::LeftButton, mods, from);
        for (int i = 1; i <= steps; ++i) {
            QMouseEvent e(QEvent::MouseMove, QPointF(from + (to - from) * i / steps), window()->mapToGlobal(QPointF(from + (to - from) * i / steps)), Qt::NoButton, Qt::LeftButton, mods);
            QCoreApplication::sendEvent(window(), &e);
            QTest::qWait(8);
        }
        QTest::mouseRelease(window(), Qt::LeftButton, mods, to);
        QTest::qWait(60);
    }
    QPoint spot(int page, double x, double y) { settle(); return ask(QStringLiteral("(() => { const b = space.stage.boxOf(%1, Qt.rect(%2, %3, 0, 0)), p = space.stage.mapToItem(null, b.x, b.y); return Qt.point(p.x, p.y) })()").arg(page).arg(x).arg(y)).toPointF().toPoint(); } // a place on a page, in the window
    void key(Qt::Key k, Qt::KeyboardModifiers mods = {}) { breathe(); QTest::keyClick(window(), k, mods); QTest::qWait(20); }
    void type(const QString& text) { for (const auto c : text) QTest::keyClick(window(), c.toLatin1()); QTest::qWait(20); }
    bool sheet() { return ask("space.asks").toBool(); }
    void still() { QTRY_VERIFY_WITH_TIMEOUT(!ask("space.folio && (space.folio.work.running || space.folio.reader.running)").toBool(), 30000); QTest::qWait(60); }
    bool picture(const QString& name) {                        // for people to look at
        const auto to = qEnvironmentVariable("PRISM_PICTURES");
        if (to.isEmpty()) return true;
        QTest::qWait(600);
        return window()->grabWindow().save(to + '/' + name + ".png");
    }

  private:
    struct Away : QObject {                                    // where no screen is
        bool eventFilter(QObject* o, QEvent* e) override {
            if (e->type() == QEvent::PlatformSurface && o->isWindowType()) { auto* w = static_cast<QWindow*>(o); w->setOpacity(0); w->setPosition(-9000, -9000); }
            return false;
        }
    } m_away;
    std::unique_ptr<Desk>                  m_desk;
    std::unique_ptr<Prism>                 m_prism;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};

inline constexpr Qt::KeyboardModifiers cmd = Qt::ControlModifier, shift = Qt::ShiftModifier, option = Qt::AltModifier;

template <class Test> int onStage(int argc, char** argv) {
    Stage           stage;
    QGuiApplication app(argc, argv);
    Test            test(stage);
    return QTest::qExec(&test, argc, argv);
}
