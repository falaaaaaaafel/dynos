// The installer from the first page to the last, with scripts that only pretend: what it asks them for, what it shows, and
// that nothing is erased without a yes.
#include "../../common/Desk.hpp"
#include "../Setup.hpp"

#include <QGuiApplication>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlExpression>
#include <QQuickItem>
#include <QQuickWindow>
#include <QSignalSpy>
#include <QTemporaryDir>
#include <QtTest>

class InstallerTest : public QObject {
    Q_OBJECT
    QTemporaryDir                          m_dir;
    QStringList                            m_warnings;
    std::unique_ptr<QQmlApplicationEngine> m_engine;
    std::unique_ptr<Desk>                  m_desk;
    std::unique_ptr<Setup>                 m_setup;
    QQuickItem*                            m_view = nullptr;
    QQuickWindow*                          m_window = nullptr;

    QString at(const QString& name) const { return m_dir.filePath(name); }
    void    write(const QString& name, const QByteArray& text, bool program = false) {
        QDir().mkpath(QFileInfo(at(name)).path());
        QFile f(at(name));
        QVERIFY(f.open(QIODevice::WriteOnly) && f.write(text) == text.size());
        f.close();
        if (program)
            QVERIFY(f.setPermissions(f.permissions() | QFile::ExeOwner));
    }
    QByteArray read(const QString& name) const { QFile f(at(name)); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray("(nothing)"); }
    QVariant   ask(const QString& what) {
        QQmlExpression e(qmlContext(m_view->childItems().first()), m_view, what);     // with the names inside of it
        const auto     v = e.evaluate();
        if (e.hasError())
            m_warnings << e.error().toString();
        return v;
    }
    void type(const QString& text) { for (const auto c : text) QTest::keyClick(m_window, c.toLatin1()); }
    static QQuickItem* view(QQuickItem* of) {
        for (auto* c : of->childItems())
            if (c->property("zoneName").isValid()) return c; else if (auto* found = view(c)) return found;
        return nullptr;
    }
    void start(const QByteArray& install) {
        write("scripts/install", install, true);
        m_engine.reset();
        m_setup  = std::make_unique<Setup>(nullptr, at("scripts"), QStringList(), at("power"));
        m_engine = std::make_unique<QQmlApplicationEngine>();
        connect(m_engine.get(), &QQmlEngine::warnings, this, [this](const auto& all) { for (const auto& e : all) m_warnings << e.toString().section('/', -1); });
        m_engine->rootContext()->setContextProperty("desk", m_desk.get());
        m_engine->rootContext()->setContextProperty("setup", m_setup.get());
        m_engine->rootContext()->setContextProperty("given", QStringList());
        m_engine->load(QUrl::fromLocalFile(at("stage/apps/installer/Main.qml")));
        QCOMPARE(m_engine->rootObjects().size(), 1);
        m_window = qobject_cast<QQuickWindow*>(m_engine->rootObjects().first());
        m_window->requestActivate();
        QVERIFY(QTest::qWaitForWindowActive(m_window));
        m_view = view(m_window->contentItem());
        QVERIFY(m_view);
    }
    void account() {
        QTRY_COMPARE(ask("setup.places.length").toInt(), 2);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "account");
        QVERIFY(!ask("ready").toBool());
        type("Ada Lovelace");
        QCOMPARE(ask("account.text").toString(), "ada");
        QTest::keyClick(m_window, Qt::Key_Tab);
        QTest::keyClick(m_window, Qt::Key_Tab);
        type("engine1");
        QTest::keyClick(m_window, Qt::Key_Return);
        type("engine");
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "account");            // the two are not the same
        type("1");
        QKeyEvent held(QEvent::KeyPress, Qt::Key_Return, Qt::NoModifier, "\r", true);
        QCoreApplication::sendEvent(m_window, &held);
        QCOMPARE(ask("now").toString(), "account");            // a key that is held down turns no page
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "check");              // one page, not two: the last look is not skipped
        QVERIFY(!m_setup->property("working").toBool());
    }

  private slots:
    void initTestCase() {
        QDir().mkpath(at("stage/apps"));
        QVERIFY(QFile::link(APPS "/installer/qml", at("stage/apps/installer")));
        QVERIFY(QFile::link(APPS "/vault/qml", at("stage/apps/vault")));
        QVERIFY(QFile::link(DYNOS_SHELL, at("stage/shell")));
        write("look.json", R"({"dark":false,"solid":true,"amount":0})");
        m_desk = std::make_unique<Desk>(at("look.json"));
        write("places.json", R"J([
            {"id":"/dev/x:9:99","disk":"/dev/x","size":116000000000,"erase":["/dev/x3"],"contents":["UNTITLED (exfat)","free space"],"picture":[{"name":"macOS","size":134000000000,"kind":"macos"},{"name":"dynOS","size":116000000000,"kind":"dynos"}]},
            {"id":"/dev/x:50:99","disk":"/dev/x","size":100000000000,"erase":[],"contents":[],"picture":[{"name":"macOS","size":134000000000,"kind":"macos"},{"name":"UNTITLED","size":16000000000,"kind":"other"},{"name":"dynOS","size":100000000000,"kind":"dynos"}]}])J");
        write("scripts/space.py", "#!/bin/sh\n[ \"$1\" = list ] && cat \"$(dirname \"$0\")/../places.json\"\n", true);
    }

    void namesAndAccounts() {
        Setup s;
        QCOMPARE(s.accountFor("  Ada Lovelace"), "ada");
        QCOMPARE(s.accountFor(QString::fromUtf8("Émilie du Châtelet")), "emilie");
        QCOMPARE(s.accountFor("3Com"), "com");
        QCOMPARE(s.accountFor(QString::fromUtf8("牛顿")), "");
        for (const auto* bad : {"", "Ada", "root", "liveuser", "1a", "a b", "ada\n"}) QVERIFY2(!s.accountFits(bad), bad);
        for (const auto* good : {"ada", "a_b-3"}) QVERIFY2(s.accountFits(good), good);
        for (const auto* bad : {"", "  ", "a:b", "a,b", "a\nb"}) QVERIFY2(!s.nameFits(bad), bad);
    }
    // Every place, by its city, its country or its offset, and none by a short name that only some know.
    void timeZones() {
        Setup      s;
        const auto ids = [&](const QString& words, int most = 5) { QStringList out; for (const auto& z : s.zonesFor(words, most)) out << z.toMap()["id"].toString(); return out; };
        QVERIFY2(s.zones().size() > 300, qPrintable(QString::number(s.zones().size())));
        QCOMPARE(ids("jak").value(0), "Asia/Jakarta");
        QCOMPARE(s.zonesFor("Jakarta", 1).value(0).toMap()["label"].toString(), "Jakarta, GMT+7");
        QCOMPARE(ids("indonesia"), QStringList({"Asia/Jakarta", "Asia/Jayapura", "Asia/Makassar", "Asia/Pontianak"}));
        QCOMPARE(ids("new y").value(0), "America/New_York");
        QCOMPARE(ids("york").value(0), "America/New_York");
        QVERIFY(ids("+7", 50).contains("Asia/Bangkok") && ids("gmt+5:45").contains("Asia/Kathmandu"));
        QVERIFY(ids("nowhere at all").isEmpty());
        QVERIFY(ids(s.zone(), 1).isEmpty() && !s.zone().isEmpty());
        for (const auto& z : s.zones())
            QVERIFY2(!z.toMap()["label"].toString().contains(QRegularExpression("WI(B|T|TA)|_")), qPrintable(z.toMap()["label"].toString()));
    }
    void timeThatIsLeft() {
        QCOMPARE(Setup::minutesLeft(0.05, 60), -1);
        QCOMPARE(Setup::minutesLeft(0.25, 120), 6);
        QCOMPARE(Setup::minutesLeft(1, 600), 0);
    }
    void charger() {
        Setup s(nullptr, {}, {}, at("power"));
        QVERIFY(s.plugged());                                  // no battery at all
        write("power/BAT0/type", "Battery\n");
        QVERIFY(!s.plugged());
        write("power/ADP1/type", "Mains\n");
        write("power/ADP1/online", "0\n");
        QVERIFY(!s.plugged());
        write("power/ADP1/online", "1\n");
        QVERIFY(s.plugged());
    }

    // By keys alone, into free space. What erases nothing is chosen from the start.
    void intoFreeSpace() {
        start("#!/bin/sh\nd=$(dirname \"$0\")/..\nprintf '%s|' \"$@\" > \"$d/asked\"\ncat > \"$d/password\"\necho '@@ 8 Copying dynOS'\nsleep 0.6\necho '@@ 80 Finishing'\necho '@@ 100 Done'\n");
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "place");
        account();
        QCOMPARE(ask("place.id").toString(), "/dev/x:50:99");
        QVERIFY(!ask("erases").toBool() && ask("ready").toBool());
        QSignalSpy over(m_setup.get(), &Setup::over);
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(m_setup->property("step").toString(), "Copying dynOS");
        m_window->close();
        QVERIFY(m_window->isVisible());                        // not in the middle of it
        QTest::keyClick(m_window, Qt::Key_Escape);
        QCOMPARE(ask("now").toString(), "work");
        QTRY_COMPARE(over.size(), 1);
        QVERIFY(over[0][0].toBool());
        QCOMPARE(read("asked"), "/dev/x:50:99|Ada Lovelace|ada|Asia/Jakarta|");
        QCOMPARE(read("password"), "engine1");
        QVERIFY(ask("good").toBool() && ask("now").toString() == "end" && ask("secret.text").toString().isEmpty());
        QCOMPARE(m_setup->property("done").toDouble(), 1.0);
    }
    // A city is typed, chosen with the arrows and taken with Return, which turns no page then. What fits nothing changes nothing.
    void anotherTimeZone() {
        start("#!/bin/sh\nprintf '%s|' \"$@\" > \"$(dirname \"$0\")/../asked\"\ncat > /dev/null\necho '@@ 100 Done'\n");
        QTest::keyClick(m_window, Qt::Key_Return);
        account();
        ask("back()");
        QCOMPARE(ask("now").toString(), "account");
        ask("where.input.forceActiveFocus()");
        type("indonesia");
        QCOMPARE(ask("where.found.length").toInt(), 4);
        QVERIFY(ask("where.open").toBool());
        QTest::keyClick(m_window, Qt::Key_Down);
        QTest::keyClick(m_window, Qt::Key_Down);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("zone").toString(), "Asia/Makassar");
        QCOMPARE(ask("where.input.text").toString(), "Makassar, GMT+8");
        QCOMPARE(ask("now").toString(), "account");
        type("zzz");
        QCOMPARE(ask("where.found.length").toInt(), 0);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("zone").toString(), "Asia/Makassar");
        QCOMPARE(ask("where.input.text").toString(), "Makassar, GMT+8");
        type("tok");
        QTest::keyClick(m_window, Qt::Key_Escape);             // closes the list, not the page
        QCOMPARE(ask("now").toString(), "account");
        QCOMPARE(ask("zone").toString(), "Asia/Makassar");
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "check");
        QSignalSpy over(m_setup.get(), &Setup::over);
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(over.size(), 1);
        QCOMPARE(read("asked"), "/dev/x:50:99|Ada Lovelace|ada|Asia/Makassar|");
    }
    // What erases something wants a yes first, and says what is lost. A failure says why, and one can try again.
    void eraseNeedsAYes() {
        start("#!/bin/sh\ncat > /dev/null\necho '@@ 3 Preparing the partitions'\necho '@! Failed at: Preparing the partitions.'\nexit 1\n");
        QFile::remove(at("asked"));
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(ask("setup.places.length").toInt(), 2);
        ask("choice = 1");
        QCOMPARE(ask("lost(place)").toString(), "UNTITLED");
        account();
        QVERIFY(ask("erases").toBool() && !ask("ready").toBool());
        QSignalSpy over(m_setup.get(), &Setup::over);
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "check");
        ask("agreed = true");
        ask("back()");
        ask("next()");
        QVERIFY(!ask("agreed").toBool());                      // the yes was for what stood there then
        ask("agreed = true");
        QTest::keyClick(m_window, Qt::Key_Return);
        QTRY_COMPARE(over.size(), 1);
        QVERIFY(!over[0][0].toBool());
        QCOMPARE(ask("why").toString(), "Failed at: Preparing the partitions.");
        QTest::keyClick(m_window, Qt::Key_Return);
        QCOMPARE(ask("now").toString(), "place");
    }
    void withoutTheScripts() {
        start("#!/bin/sh\n");
        QFile::rename(at("scripts/space.py"), at("scripts/gone"));
        m_setup->look();
        QTRY_VERIFY(!m_setup->property("looking").toBool());
        QCOMPARE(m_setup->property("places").toList().size(), 0);
        ask("page = 1");
        QVERIFY(!ask("ready").toBool());
        QFile::rename(at("scripts/gone"), at("scripts/space.py"));
    }
    void cleanup() { const auto all = m_warnings.join(" | "); m_warnings.clear(); QCOMPARE(all, QString()); }
    void cleanupTestCase() { m_engine.reset(); }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QT_QUICK_BACKEND", "software");
    QGuiApplication app(argc, argv);
    app.setOrganizationName("dynos");
    app.setApplicationName("installer-test");
    app.setQuitOnLastWindowClosed(false);
    InstallerTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "installer_test.moc"
