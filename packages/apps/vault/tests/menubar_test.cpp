// What the desktop gets that shows the menus of Vault in its island, and what happens when it chooses one of them.
#include "../../common/Menus.hpp"
#include "Stage.hpp"

#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusReply>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

class MenubarTest : public QObject {
    Q_OBJECT
    Stage&  s;
    Ground& g;

    QJsonArray all() { return QJsonDocument::fromJson(s.desk().menus()->All().toUtf8()).array(); }
    static QJsonObject in(const QJsonArray& items, const QString& name) {
        for (const auto& i : items)
            if (const auto o = i.toObject(); o["label"].toString() == name || o["title"].toString() == name)
                return o;
        return {};
    }
    QJsonObject entry(const QString& menu, const QString& name) { return in(in(all(), menu)["items"].toArray(), name); }
    void        choose(const QJsonObject& item) {
        QVERIFY(!item["id"].toString().isEmpty());
        s.desk().menus()->Choose(item["id"].toString(), "[]");
    }

  public:
    explicit MenubarTest(Stage& stage) : s(stage), g(stage.ground) {}

  private slots:
    void cleanup() {
        s.stop();
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }
    void menus() {
        s.open(s.set("a", {"a.txt", "b.txt"}), 2);
        QStringList titles;
        for (const auto& m : all())
            titles << m.toObject()["title"].toString();
        QCOMPARE(titles, (QStringList{"File", "Edit", "View", "Go", "Window", "Help"}));
        QCOMPARE(entry("File", "New Folder")["key"].toString(), "⇧⌘N");
        QCOMPARE(entry("File", "Move to Trash")["key"].toString(), "⌘⌫");
        QVERIFY(!entry("File", "New Folder")["off"].toBool() && entry("File", "Duplicate")["off"].toBool()); // nothing is chosen
        QVERIFY(entry("View", "as Icons")["checked"].toBool() && !entry("View", "as List")["checked"].toBool());
        s.type("a");
        QTRY_VERIFY(!entry("File", "Duplicate")["off"].toBool());
        choose(entry("File", "Duplicate"));
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"a copy.txt", "a.txt", "b.txt"}));
        QTRY_VERIFY(!entry("Edit", "Undo Copy of “a.txt”").isEmpty() || !entry("Edit", "Undo Duplicate of “a.txt”").isEmpty());
        choose(in(entry("View", "Sort By")["items"].toArray(), "Size"));
        QCOMPARE(s.ask("space.pane.list.sort").toString(), "size");
        QVERIFY(in(entry("View", "Sort By")["items"].toArray(), "Size")["checked"].toBool());
    }
    void notBehindAQuestion() {
        s.open(s.set("d", {"a.txt"}), 1);
        s.type("a");
        const auto trash = entry("File", "Move to Trash");
        s.key(Qt::Key_Backspace, cmd | option);                // for good? A question
        QTest::qWait(200);
        QVERIFY(s.ask("space.asks").toBool());
        choose(trash);
        s.settled();
        QCOMPARE(s.names("d"), QStringList{"a.txt"});
        s.key(Qt::Key_Escape);
    }
    void theWindowThatIsUsed() {
        s.open(s.set("c", {"a.txt"}), 1);
        s.key(Qt::Key_N, cmd);
        QCOMPARE(s.windows().size(), 2);
        auto* second = s.windows().last();
        second->requestActivate();
        QTRY_VERIFY(second->isActive());
        choose(entry("View", "as List"));
        QCOMPARE(s.ask("space.pane.view", second).toString(), "list");
        QCOMPARE(s.ask("space.pane.view").toString(), "icons");
        second->close();
        QTRY_COMPARE(s.windows().size(), 1);
        QTest::qWait(50);
        QCOMPARE(all().size(), 6);                             // the first one again
        QVERIFY(entry("View", "as Icons")["checked"].toBool());
    }
    void overTheBus() {
        auto bus = QDBusConnection::sessionBus();
        if (!bus.isConnected())
            QSKIP("no session bus here");
        s.open(s.set("e", {"a.txt"}), 1);
        QDBusInterface     far(Menus::name(QCoreApplication::applicationPid()), "/org/dynos/Menus", "org.dynos.Menus", bus);
        QDBusReply<QString> said = far.call("All");
        QVERIFY2(said.isValid(), qPrintable(said.error().message()));
        QCOMPARE(QJsonDocument::fromJson(said.value().toUtf8()).array().size(), 6);
        far.call("Choose", "view:list", "[]");
        QTRY_COMPARE(s.ask("space.pane.view").toString(), "list");
    }
};

int main(int argc, char** argv) { return onStage<MenubarTest>(argc, argv); }
#include "menubar_test.moc"
