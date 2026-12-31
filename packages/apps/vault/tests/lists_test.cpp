// What a view shows: reading, order, groups, unfolding, choosing, live changes, search and the recent files.
#include "../model/Listing.hpp"
#include "../model/Recent.hpp"
#include "Ground.hpp"

#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QSignalSpy>
#include <ctime>

class ListsTest : public QObject {
    Q_OBJECT
    Ground& g;

    static QStringList names(const Listing& l) {
        QStringList all;
        for (int i = 0; i < l.count(); ++i)
            all << l.get(i)["name"].toString();
        return all;
    }
    void age(const QString& name, int days) {
        QFile f(g.path(name));
        QVERIFY(f.open(QIODevice::ReadWrite) && f.setFileTime(QDateTime::currentDateTime().addDays(-days), QFileDevice::FileModificationTime));
    }

  public:
    explicit ListsTest(Ground& ground) : g(ground) {}

  private slots:
    void sorts() {
        g.write("s/b.txt", "12345");
        g.write("s/a.png", "1");
        g.write("s/file10");
        g.write("s/file2");
        g.write("s/.dot");
        g.folder("s/z");
        age("s/b.txt", 3);
        age("s/a.png", 40);
        Listing l;
        l.setLocation(g.path("s/"));
        QTRY_COMPARE(names(l), (QStringList{"z", "a.png", "b.txt", "file2", "file10"}));
        QCOMPARE(l.title(), "s");
        l.setFoldersFirst(false);
        QCOMPARE(names(l).last(), "z");
        l.setBackwards(true);
        QCOMPARE(names(l), (QStringList{"z", "file10", "file2", "b.txt", "a.png"}));
        l.setBackwards(false);
        l.setFoldersFirst(true);
        l.setSort("size");
        QCOMPARE(names(l)[1], "b.txt");                        // the largest first
        l.setSort("modified");
        QCOMPARE(names(l).last(), "a.png");
        l.setHidden(true);
        QVERIFY(names(l).contains(".dot"));
        l.setHidden(false);
        l.setGrouping("date");
        const auto sections = l.property("sections").toList();
        QCOMPARE(sections.size(), 3);
        QCOMPARE(sections[0].toMap()["title"].toString(), "Today");
        QCOMPARE(sections[0].toMap()["count"].toInt(), 3);
        QCOMPARE(sections[1].toMap()["title"].toString(), "Previous 7 Days");
        QCOMPARE(l.seek("FILE1"), names(l).indexOf("file10"));
    }
    void seesWhatOthersDo() {
        g.write("w/a");
        g.folder("w/sub");
        Listing l;
        l.setLocation(g.path("w"));
        QTRY_COMPARE(l.count(), 2);
        l.pick(l.indexOf(g.path("w/a")));
        g.write("w/b");
        QTRY_COMPARE_WITH_TIMEOUT(l.count(), 3, 8000);
        QCOMPARE(l.paths(), QStringList{g.path("w/a")});       // what was chosen stays so
        l.unfold(l.indexOf(g.path("w/sub")), true);
        g.write("w/sub/inside");
        QTRY_COMPARE_WITH_TIMEOUT(l.count(), 4, 8000);
        QCOMPARE(l.get(l.indexOf(g.path("w/sub/inside")))["depth"].toInt(), 1);
        l.unfold(l.indexOf(g.path("w/sub")), false);
        QCOMPARE(l.count(), 3);
        QFile::remove(g.path("w/a"));
        QTRY_COMPARE_WITH_TIMEOUT(l.count(), 2, 8000);
        QCOMPARE(l.picks(), 0);
        l.pickPaths({g.path("w/later")});                      // chosen before it is there
        QSignalSpy appeared(&l, &Listing::appeared);
        g.write("w/later");
        QTRY_COMPARE_WITH_TIMEOUT(appeared.count(), 1, 8000);
        QCOMPARE(l.paths(), QStringList{g.path("w/later")});
        QDir(g.path("w")).removeRecursively();                 // the folder itself goes: so do we, to the one around it
        QTRY_COMPARE_WITH_TIMEOUT(l.location(), g.path(), 8000);
    }
    void picks() {
        for (const auto* n : {"1", "2", "3", "4", "5"})
            g.write(QString("p/") + n);
        Listing l;
        l.setLocation(g.path("p"));
        QTRY_COMPARE(l.count(), 5);
        l.pick(1);
        l.pick(3, false, true);
        QCOMPARE(l.picks(), 3);
        l.pick(2, false, true);                                // the range is drawn again from where it began
        QCOMPARE(l.picks(), 2);
        l.pick(4, true);
        QCOMPARE(l.picks(), 3);
        l.pick(4, true);
        QCOMPARE(l.picks(), 2);
        l.holdPicks();
        l.pickMany({0, 1}, true);                              // a rubber band with ⌘ turns them round
        QCOMPARE(l.paths(), (QStringList{g.path("p/1"), g.path("p/3")}));
        l.pickMany({4}, true);
        QCOMPARE(l.picks(), 3);
        l.pickAll();
        QCOMPARE(l.picks(), 5);
        QVERIFY(l.summary().startsWith("5 of 5 selected"));
    }
    void aLargeFolder() {
        const auto big = Files::bytes(g.folder("big"));
        for (int i = 0; i < 50000; ++i)
            QVERIFY(::close(::open(big + "/file " + QByteArray::number(i * 7919 % 50000), O_CREAT | O_WRONLY, 0644)) == 0);
        Listing       l;
        QElapsedTimer all;
        QTimer        beat;                                    // the longest work in which the window could not move
        qint64        longest = 0, since = 0;
        const auto    worked = [] { timespec t; ::clock_gettime(CLOCK_THREAD_CPUTIME_ID, &t); return t.tv_sec * 1000 + t.tv_nsec / 1000000; }; // of this thread: another program's turn is no fault of ours
        connect(&beat, &QTimer::timeout, this, [&] { const auto now = worked(); longest = qMax(longest, now - since); since = now; });
        beat.start(0);
        all.start();
        l.setLocation(g.path("big"));
        qInfo("beginning took %lld ms", all.elapsed());        // on a Mac Qt lists the folder to watch it; inotify does not
        since = worked();
        QTRY_COMPARE_WITH_TIMEOUT(l.count(), 50000, 20000);
        QTest::qWait(1);
        qInfo("50 000 files: there after %lld ms, the longest standstill was %lld ms", all.elapsed(), longest);
        QCOMPARE(l.get(12345)["name"].toString(), "file 12345");
        QVERIFY2(longest < 600, qPrintable(QString::number(longest)));
        QDir(g.path("big")).removeRecursively();
    }

    void knowsNamesWithoutAnEnding() {                         // as the database does, though it is not asked for each
        for (const auto* name : {"Makefile", "makefile", "README", "readme-first", "Dockerfile", "COPYING", "notes~", "core", "file 12", "0A1B2C", "ideal", "changelogs"}) {
            g.write(QString("bare/") + name, "");             // nothing to be read in it
            const auto e = Entries::of(g.path("bare/") + name);
            QVERIFY(e);
            QCOMPARE(e->mime, QMimeDatabase().mimeTypeForFile(name, QMimeDatabase::MatchExtension).name());
        }
    }

    void searches() {
        g.write("f/Bridge plan.txt", "an arch");
        g.write("f/deep/er/bridge.txt", "THE Arch of the bridge");
        g.write("f/deep/tower.txt", "steel");
        g.write("f/.git/bridge", "arch");
        g.write("f/deep/bridge.png", QByteArray(3000, 'x'));
        Tags::set(g.path("f/deep/tower.txt"), {"Red"});
        const auto find = [&](Query q) {
            q.root = g.path("f");
            QStringList all;
            Search::run(q, std::make_shared<std::atomic<bool>>(false), [&](const QList<Entry>& some) { for (const auto& e : some) all << e.path.mid(q.root.size() + 1); });
            all.sort();
            return all;
        };
        Query q;
        QCOMPARE(find(q), QStringList());
        q.text = "BRIDGE";
        QCOMPARE(find(q), (QStringList{"Bridge plan.txt", "deep/bridge.png", "deep/er/bridge.txt"}));
        q.group = "image";
        QCOMPARE(find(q), QStringList{"deep/bridge.png"});
        q.group.clear();
        q.text = "plan bridge";                                // all of the words, in any order
        QCOMPARE(find(q), QStringList{"Bridge plan.txt"});
        q.text   = "arch";
        q.inside = true;
        QCOMPARE(find(q), (QStringList{"Bridge plan.txt", "deep/er/bridge.txt"}));
        q = {};
        q.tag = "Red";
        QCOMPARE(find(q), QStringList{"deep/tower.txt"});
        q = {};
        q.least = 1000;
        QCOMPARE(find(q), QStringList{"deep/bridge.png"});
        q = {};
        q.text = "bridge";
        q.hidden = true;
        QCOMPARE(find(q).size(), 4);
        QCOMPARE(Query::from(q.map()).map(), q.map());
        Listing l;
        l.setLocation("tag:Red");                              // below home, where the test has nothing
        QTRY_VERIFY(!l.property("busy").toBool());
        QCOMPARE(l.count(), 0);
        QCOMPARE(l.folder(), "");
    }
    void leavesASearch() {                                     // for a folder: what is still found does not land in it
        for (int i = 0; i < 4000; ++i)
            g.write(QStringLiteral("many/%1/leaf%2").arg(i / 100).arg(i));
        g.write("one/only.txt");
        const auto search = "search:" + QString::fromUtf8(QJsonDocument(QJsonObject{{"root", g.path("many")}, {"text", "leaf"}}).toJson(QJsonDocument::Compact));
        for (int wait = 0; wait < 60; wait += 5) {
            Listing l;
            l.setLocation(search);
            QTest::qWait(wait);
            l.setLocation(g.path("one"));
            QTRY_COMPARE(names(l), QStringList{"only.txt"});
            QTest::qWait(100);
            QCOMPARE(names(l), QStringList{"only.txt"});
            QVERIFY(!l.property("busy").toBool());
        }
    }
    void keepsUp() {                                           // with a program that unpacks without a pause
        g.write("fill/first");
        Listing l;
        l.setLocation(g.path("fill"));
        QTRY_COMPARE(l.count(), 1);
        int seen = 0;
        for (int i = 0; i < 60; ++i) {
            g.write(QStringLiteral("fill/%1").arg(i));
            QTest::qWait(30);
            seen = std::max(seen, l.count());
        }
        QVERIFY(seen > 5);
        QTRY_COMPARE(l.count(), 61);
    }
    void recents() {
        const auto a = g.write("r/a.txt"), b = g.write("r/b.txt");
        Recent::add({a});
        Recent::add({b});
        Recent::add({g.path("r/gone")});
        const auto xbel = "<?xml version=\"1.0\"?><xbel><bookmark href=\"file://" + g.write("r/c d.txt").toUtf8().replace(' ', "%20") + "\" visited=\"2001-01-01T00:00:00Z\"/></xbel>";
        g.write("../home/.local/share/recently-used.xbel", xbel);
        auto all = Recent::all();
        QCOMPARE(all.last(), g.path("r/c d.txt"));
        all.sort();
        QCOMPARE(all, (QStringList{a, b, g.path("r/c d.txt")}));
    }
};

int main(int argc, char** argv) { return onGround<ListsTest>(argc, argv); }
#include "lists_test.moc"
