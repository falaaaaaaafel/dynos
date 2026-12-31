// The whole app without a screen: its own QML with pretended films in a home of its own, played with keys and the mouse.
#pragma once
#include "../../common/Desk.hpp"
#include "Ground.hpp"
#include "Types.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSettings>
#include <QtTest>
#include <functional>

class Stage {
  public:
    Ground      ground;
    QStringList warnings;

    Stage() {                                                  // before there is an application
        qputenv("CFFIXED_USER_HOME", qgetenv("HOME"));         // the Mac asks for the home folder in its own way
        qputenv("QT_QPA_PLATFORM", "offscreen");
        qputenv("QT_QUICK_BACKEND", "software");
        qputenv("QT_LOGGING_RULES", "qt.qpa.fonts=false");
        QSettings::setDefaultFormat(QSettings::IniFormat);
        QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, ground.home.filePath(".config"));
        Types::beforeQt();
    }
    // `orders`: what the command line would say. The look is without glass, which nobody can draw here.
    void start(const QStringList& open = {}, const QString& record = {}) {
        QGuiApplication::setOrganizationName("dynos");
        QGuiApplication::setApplicationName("photon");
        QGuiApplication::setQuitOnLastWindowClosed(false);
        QSettings().clear();
        const auto look = ground.write("look.json", R"({"dark":false,"solid":true,"amount":0})");
        QDir().mkpath(ground.home.filePath("stage/apps"));
        QFile::link(PHOTON_SOURCE "/qml", ground.home.filePath("stage/apps/photon"));
        QFile::link(PHOTON_SOURCE "/../vault/qml", ground.home.filePath("stage/apps/vault"));
        QFile::link(DYNOS_SHELL, ground.home.filePath("stage/shell"));
        stop();
        m_desk   = std::make_unique<Desk>(look);
        m_engine = std::make_unique<QQmlApplicationEngine>();
        QObject::connect(m_engine.get(), &QQmlEngine::warnings, m_engine.get(), [this](const QList<QQmlError>& all) { for (const auto& e : all) warnings << e.toString().section('/', -1); });
        m_engine->rootContext()->setContextProperty("desk", m_desk.get());
        m_photon = Types::add(*m_engine, ground.home.filePath("stage/apps/photon"));
        m_engine->rootContext()->setContextProperty("orders", QVariantMap{{"open", open}, {"record", record}});
        m_engine->load(QUrl::fromLocalFile(ground.home.filePath("stage/apps/photon/Main.qml")));
        QVERIFY(!m_engine->rootObjects().isEmpty());
        // Dialogs for files are answered by the test.
        of(root(), "dialog = Qt.createQmlObject('import QtQuick; QtObject { property var asked: null; function put(what) { asked = what } }', app)");
        QTest::qWait(60);
    }
    void stop() { m_engine.reset(), m_desk.reset(), m_photon = nullptr; }
    Photon&  photon() { return *m_photon; }
    QObject* root() const { return m_engine->rootObjects().value(0); }
    QVariant of(QObject* object, const QString& what) {        // asked in the words of that object
        QQmlExpression e(qmlContext(object), object, what);
        const auto     v = e.evaluate();
        if (e.hasError())
            warnings << e.error().toString().section('/', -1);
        return v;
    }
    QList<QQuickWindow*> windows() {
        QList<QQuickWindow*> all;
        for (const auto& w : root()->property("windows").toList())
            all << qobject_cast<QQuickWindow*>(w.value<QObject*>());
        return all;
    }
    QQuickWindow* window() { return windows().value(0); }
    QQuickWindow* taker() { return qobject_cast<QQuickWindow*>(root()->property("taker").value<QObject*>()); }
    QVariant      ask(const QString& what) { return of(window(), what); }
    void          run(const QString& id) { ask("theatre.run('" + id + "')"); }
    // Asked where Menus.js and Deeds.js are known.
    QVariant inside(const QString& what) { return of(ask("theatre").value<QQuickItem*>()->childItems().value(0), what); }
    QVariantMap asked() { return of(root(), "dialog.asked").toMap(); }
    void        answer(const QStringList& paths) {
        QStringList uris;
        for (const auto& p : paths) uris << QUrl::fromLocalFile(p).toString();
        photon().chooser()->answer(uris);
        QTest::qWait(30);
    }
    // Is its middle in sight, or has it been scrolled away?
    static bool inSight(const QQuickItem* i) {
        const auto at = i->mapToScene({i->width() / 2, i->height() / 2});
        for (const auto* p = i->parentItem(); p; p = p->parentItem())
            if ((p->clip() || !p->parentItem()) && !p->mapRectToScene({0, 0, p->width(), p->height()}).contains(at))
                return false;
        return true;
    }
    // The uppermost visible item of which something is true.
    static QQuickItem* seek(QQuickItem* in, const std::function<bool(QQuickItem*)>& right) {
        auto inside = in->childItems();
        std::stable_sort(inside.begin(), inside.end(), [](auto* a, auto* b) { return a->z() < b->z(); });
        for (auto it = inside.rbegin(); it != inside.rend(); ++it)
            if ((*it)->isVisible())
                if (auto* found = seek(*it, right))
                    return found;
        return right(in) ? in : nullptr;
    }
    static QPoint middle(const QQuickItem* i) { return i ? i->mapToScene({i->width() / 2, i->height() / 2}).toPoint() : QPoint(-1, -1); }
    QPoint        word(const QString& text, QQuickWindow* w = nullptr) {
        return middle(seek((w ? w : window())->contentItem(), [&](QQuickItem* i) { return i->inherits("QQuickText") && i->property("text").toString() == text && inSight(i); }));
    }
    QPoint named(const QString& hint, QQuickWindow* w = nullptr) { // a button with a picture is found by what it is called
        return middle(seek((w ? w : window())->contentItem(), [&](QQuickItem* i) { const auto h = i->property("hint"); return h.isValid() && h.toString() == hint && inSight(i); }));
    }
    void click(const QPoint& at, QQuickWindow* w = nullptr, Qt::MouseButton button = Qt::LeftButton) {
        QTest::mouseMove(w ? w : window(), at);
        QTest::mouseClick(w ? w : window(), button, {}, at);
        QTest::qWait(60);
    }
    // What is still falling into its place is not clicked on; nobody could.
    QPoint rest(const QString& text, QQuickWindow* w = nullptr) {
        QPoint at(-1, -1);
        for (int i = 0, still = 0; i < 100 && still < 4; ++i) {
            auto now = word(text, w);
            if (now.x() < 0)
                now = named(text, w);
            still = now == at && now.x() >= 0 ? still + 1 : 0;
            at    = now;
            QTest::qWait(20);
        }
        return at;
    }
    void click(const QString& text, QQuickWindow* w = nullptr) {
        const auto at = rest(text, w);
        QVERIFY2(at.x() >= 0, qPrintable("nowhere: " + text));
        click(at, w);
    }
    void pull(const QPoint& from, const QPoint& to, int steps = 10) {
        QTest::mousePress(window(), Qt::LeftButton, {}, from);
        for (int i = 1; i <= steps; ++i)
            QTest::mouseMove(window(), from + (to - from) * i / steps), QTest::qWait(16);
        QTest::mouseRelease(window(), Qt::LeftButton, {}, to);
        QTest::qWait(60);
    }
    void key(Qt::Key k, Qt::KeyboardModifiers mods = {}, QQuickWindow* w = nullptr) { QTest::keyClick(w ? w : window(), k, mods), QTest::qWait(20); }

  private:
    std::unique_ptr<Desk>                  m_desk;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    Photon*                                m_photon = nullptr;
};

inline constexpr Qt::KeyboardModifiers cmd = Qt::ControlModifier, shift = Qt::ShiftModifier, option = Qt::AltModifier;
