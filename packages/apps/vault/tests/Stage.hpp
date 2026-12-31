// The whole app without a screen: its own QML with real files in a temporary home, played with keys and the mouse.
#pragma once
#include "../../common/Desk.hpp"
#include "../model/Bus.hpp"
#include "../model/Thumbs.hpp"
#include "../model/Vault.hpp"
#include "Ground.hpp"

#include <QGuiApplication>
#include <QImage>
#include <QPainter>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <functional>

class Stage {
  public:
    Ground      ground;
    QStringList warnings;

    Stage() {                                                  // before there is an application
        const auto home = Files::text(qgetenv("HOME"));
        qputenv("CFFIXED_USER_HOME", qgetenv("HOME"));         // the Mac asks for the home folder in its own way
        qputenv("XDG_DATA_DIRS", qgetenv("HOME") + "/share");  // no app of this computer: opened for real, it stays, and ctest waits for it
        QDir().mkpath(home + "/share");
        QFile::link("/usr/share/mime", home + "/share/mime");  // but the types of files, which Linux keeps there
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_QUICK_BACKEND", "software");
        qputenv("QT_LOGGING_RULES", "qt.qpa.fonts=false;kf.*=false");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, home + "/.config");
        for (const auto* name : {"Desktop", "Documents", "Downloads", "Pictures", "Music", "Movies"})
            QDir().mkpath(home + '/' + name);
    }
    // `given`: what the command line would say. The look is without glass, which nobody can draw here.
    void start(const QStringList& given, bool dark = false, bool calm = false) {
        QGuiApplication::setOrganizationName("dynos");
        QGuiApplication::setApplicationName("vault");
        QGuiApplication::setQuitOnLastWindowClosed(false);
        const auto look = ground.path("../look.json");
        QFile      f(look);
        const auto json = QStringLiteral(R"({"dark":%1,"solid":true,"amount":%2})").arg(dark ? "true" : "false").arg(calm ? 0 : 1).toUtf8();
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(json) == json.size());
        f.close();
        QDir().mkpath(ground.path("../stage/apps"));
        QFile::link(VAULT_SOURCE "/qml", ground.path("../stage/apps/vault"));
        QFile::link(DYNOS_SHELL, ground.path("../stage/shell"));
        m_engine.reset();
        m_desk   = std::make_unique<Desk>(look);
        m_vault  = std::make_unique<Vault>();
        m_engine = std::make_unique<QQmlApplicationEngine>();
        QObject::connect(m_engine.get(), &QQmlEngine::warnings, m_engine.get(), [this](const QList<QQmlError>& all) {
            // Not a mistake: a view was left while Qt was still filling the part of it that nobody sees yet. A busy computer does that.
            if (all.last().description().contains("destroyed during incubation"))
                return;
            for (const auto& e : all)
                warnings << e.toString().section('/', -1);
        });
        m_engine->addImageProvider("file", new Thumbs);
        m_engine->rootContext()->setContextProperty("desk", m_desk.get());
        m_engine->rootContext()->setContextProperty("vault", m_vault.get());
        m_engine->rootContext()->setContextProperty("given", given);
        m_engine->load(QUrl::fromLocalFile(ground.path("../stage/apps/vault/Main.qml")));
        QVERIFY(!m_engine->rootObjects().isEmpty());
        for (auto* w : QGuiApplication::topLevelWindows())
            w->requestActivate();
        QTest::qWait(50);
    }
    void stop() { m_engine.reset(); m_vault.reset(); m_desk.reset(); }
    Vault&               vault() { return *m_vault; }
    Desk&                desk() { return *m_desk; }
    QList<QQuickWindow*> windows() const {
        QList<QQuickWindow*> all;
        for (const auto& w : m_engine->rootObjects().first()->property("windows").toList())
            all << qobject_cast<QQuickWindow*>(w.value<QObject*>());
        return all;
    }
    QQuickWindow* window() const { return windows().value(0); }

    // Asks a window something in its own words: "space.pane.list.count".
    QVariant ask(const QString& what, QQuickWindow* w = nullptr) {
        auto*          of = w ? w : window();
        QQmlExpression e(qmlContext(of), of, what);
        const auto     v = e.evaluate();
        if (e.hasError())
            warnings << e.error().toString();
        return v;
    }
    // The uppermost visible item of which something is true.
    QQuickItem* seek(const std::function<bool(QQuickItem*)>& right, QQuickItem* in = nullptr) const {
        in = in ? in : window()->contentItem();
        auto inside = in->childItems();
        std::stable_sort(inside.begin(), inside.end(), [](auto* a, auto* b) { return a->z() < b->z(); });
        for (auto it = inside.rbegin(); it != inside.rend(); ++it)
            if ((*it)->isVisible())
                if (auto* found = seek(right, *it))
                    return found;
        return right(in) ? in : nullptr;
    }
    static QPoint middle(const QQuickItem* i) { return i ? i->mapToScene({i->width() / 2, i->height() / 2}).toPoint() : QPoint(-1, -1); }
    // The middle of a word, as a person would look for it: in a menu, a sheet, the sidebar.
    QPoint word(const QString& text, QQuickItem* in = nullptr) const {
        return middle(seek([&](QQuickItem* i) { return i->inherits("QQuickText") && i->property("text").toString() == text; }, in));
    }
    void click(const QPoint& at, Qt::MouseButton button = Qt::LeftButton, Qt::KeyboardModifiers mods = {}) { QTest::mouseClick(window(), button, mods, at); QTest::qWait(60); }
    void click(const QString& text) {
        const auto at = word(text);
        QVERIFY2(at.x() >= 0, qPrintable("nowhere: " + text));
        QTest::mouseMove(window(), at);
        click(at);
    }
    void pull(const QPoint& from, const QPoint& to, int steps = 10) { // with the left button
        QTest::mousePress(window(), Qt::LeftButton, {}, from);
        for (int i = 1; i <= steps; ++i) {
            QTest::mouseMove(window(), from + (to - from) * i / steps);
            QTest::qWait(16);
        }
        QTest::mouseRelease(window(), Qt::LeftButton, {}, to);
        QTest::qWait(60);
    }
    // A folder of its own for a test, open in a window.
    QString set(const QString& name, const QStringList& files) {
        QDir(ground.path(name)).removeRecursively();
        for (const auto& f : files)
            f.endsWith('/') ? void(ground.folder(name + '/' + f)) : void(ground.write(name + '/' + f, "content of " + f.toUtf8()));
        return ground.path(name);
    }
    void open(const QString& folder, int count, const QString& view = "icons") {
        start({folder});
        ask("space.run('view:" + view + "')");
        QTRY_COMPARE(ask("space.pane.list.count").toInt(), count);
        QTest::qWait(50);
    }
    void settled() { QTRY_VERIFY_WITH_TIMEOUT(!vault().jobs()->busy(), 20000); QTest::qWait(150); }
    QStringList names(const QString& folder) { return QDir(ground.path(folder)).entryList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name); }

    void key(Qt::Key k, Qt::KeyboardModifiers mods = {}) { QTest::keyClick(window(), k, mods); QTest::qWait(20); }
    void type(const QString& text) { for (const auto c : text) QTest::keyClick(window(), c.toLatin1()); QTest::qWait(20); }
    // The middle of the picture of a file, in the window, once it has come to rest there.
    QPoint spot(const QString& name) {
        const auto where = QStringLiteral("(() => { const b = space.pane.board, l = space.pane.list; for (let i = 0; i < l.count; ++i) if (l.get(i).name === '%1') { const s = b.slotOf(i), p = s.mapToItem(null, b.lines ? 40 : s.width / 2, b.lines ? 12 : b.size / 2); return Qt.point(p.x, p.y) } return Qt.point(-1, -1) })()").arg(name);
        for (auto was = ask(where);; QTest::qWait(50))
            if (const auto now = std::exchange(was, ask(where)); now == was)
                return now.toPointF().toPoint();
    }
    bool picture(const QString& name) {                        // for people to look at
        const auto to = qEnvironmentVariable("VAULT_PICTURES");
        if (to.isEmpty())
            return true;
        QTest::qWait(700);
        return window()->grabWindow().save(to + '/' + name + ".png");
    }

  private:
    std::unique_ptr<Desk>                  m_desk;
    std::unique_ptr<Vault>                 m_vault;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
};

inline constexpr Qt::KeyboardModifiers cmd = Qt::ControlModifier, shift = Qt::ShiftModifier, option = Qt::AltModifier;

template <class Test> int onStage(int argc, char** argv) {
    Stage           stage;
    QGuiApplication app(argc, argv);
    Test            test(stage);
    return QTest::qExec(&test, argc, argv);
}
