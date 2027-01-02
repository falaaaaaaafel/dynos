// What must never go wrong: the files of the user. Everything happens in a temporary folder.
#include "../core/Tidy.hpp"
#include "Ground.hpp"

#include <QElapsedTimer>
#include <csignal>
#include <sys/resource.h>
#include <thread>

class FilesTest : public QObject {
    Q_OBJECT

    static void unlock(const Ground& g, const QString& folder) { ::chmod(Files::bytes(g.path(folder + "/locked")), 0700); }

  private slots:
    void copyKeepsEverything() {
        Ground g;
        g.everything();
        const bool tags = Tags::set(g.path("from/plain.txt"), {"Red", "Work"}).isEmpty();
        g.folder("to");
        Deed       deed;
        const auto out = deed(order(Order::Copy, {g.path("from")}, g.path("to")));
        QCOMPARE(out.troubles, QStringList());
        QCOMPARE(out.made, QStringList{g.path("to/from")});
        QCOMPARE(Ground::portrait(g.path("to/from")), Ground::portrait(g.path("from")));
        QCOMPARE(deed.watch.done.load(), deed.watch.total.load());
        QCOMPARE(deed.watch.items.load(), deed.watch.count.load());
        for (const auto* name : {"plain.txt", "deep"}) {
            struct stat a, b;
            QVERIFY(Files::look(Files::bytes(g.path("from/") + name), &a) && Files::look(Files::bytes(g.path("to/from/") + name), &b));
            QCOMPARE(qint64(b.st_mtime), qint64(1234567890));
            QCOMPARE(qint64(a.st_mtime), qint64(b.st_mtime));
        }
        if (tags)
            QCOMPARE(Tags::of(g.path("to/from/plain.txt")), (QStringList{"Red", "Work"}));
        QVERIFY(g.clean());
        unlock(g, "from");
        unlock(g, "to/from");
    }
    void toItself() {
        Ground g;
        g.write("a.txt", "one");
        g.write("d/in", "two");
        QCOMPARE(act(order(Order::Copy, {g.path("a.txt")}, g.path())).made, QStringList{g.path("a copy.txt")});
        QCOMPARE(act(order(Order::Copy, {g.path("a.txt")}, g.path())).made, QStringList{g.path("a copy 2.txt")});
        QCOMPARE(act(order(Order::Duplicate, {g.path("a copy.txt"), g.path("d")})).made, (QStringList{g.path("a copy 3.txt"), g.path("d copy")}));
        const auto before = g.portrait();
        const auto out    = act(order(Order::Move, {g.path("a.txt"), g.path("d")}, g.path()));
        QVERIFY(out.troubles.isEmpty() && out.steps.isEmpty());
        QCOMPARE(g.portrait(), before);
    }
    void intoItself() {
        Ground g;
        g.write("d/e/f", "x");
        QFile::link(g.path("d/e"), g.path("way"));             // the same by another way
        const auto before = g.portrait();
        for (const auto verb : {Order::Copy, Order::Move})
            for (const auto* into : {"d", "d/e", "way"})
                QCOMPARE(act(order(verb, {g.path("d")}, g.path(into))).troubles, QStringList{"“d” cannot be put into itself."});
        QCOMPARE(g.portrait(), before);
        QCOMPARE(act(order(Order::NewFolder, {QDir::homePath()}, g.path(), {"n"})).troubles.size(), 1);
        QVERIFY(QFile::exists(QDir::homePath()));
    }
    void clashes() {
        const auto start = [](Ground& g) {
            g.write("a/x.txt", "new");
            g.write("b/x.txt", "old");
            g.write("a/dir/same", "new");
            g.write("a/dir/only a", "a");
            g.write("b/dir/same", "old");
            g.write("b/dir/only b", "b");
        };
        for (const bool move : {false, true}) {
            const auto verb = move ? Order::Move : Order::Copy;
            Ground     g;
            start(g);
            const auto before = g.portrait();
            const auto file = order(verb, {g.path("a/x.txt")}, g.path("b")), folder = order(verb, {g.path("a/dir")}, g.path("b"));
            const auto again = [&](const Outcome& out) { return undo(out).troubles.isEmpty() && g.portrait() == before; };

            auto out = act(file, {Answer::Skip, false});
            QVERIFY(out.steps.isEmpty() && g.portrait() == before);
            QVERIFY(act(file, {Answer::Stop, false}).stopped && g.portrait() == before);

            out = act(file, {Answer::KeepBoth, false});
            QCOMPARE(g.read("b/x 2.txt"), QByteArray("new"));
            QCOMPARE(g.read("b/x.txt"), QByteArray("old"));
            QVERIFY(again(out));

            out = act(file, {Answer::Replace, false});
            QCOMPARE(g.read("b/x.txt"), QByteArray("new"));
            QCOMPARE(g.there("a/x.txt"), !move);
            const auto held = Trash::all();                    // what was replaced is not lost
            QVERIFY(std::any_of(held.begin(), held.end(), [&](const auto& item) { return item.origin == g.path("b/x.txt"); }));
            QVERIFY(again(out));

            out = act(folder, {Answer::Merge, true});          // folders are merged, the file in both is skipped
            QCOMPARE(g.read("b/dir/same"), QByteArray("old"));
            QCOMPARE(g.read("b/dir/only a"), QByteArray("a"));
            QCOMPARE(g.read("b/dir/only b"), QByteArray("b"));
            QCOMPARE(g.there("a/dir/only a"), !move);
            QCOMPARE(g.read("a/dir/same"), QByteArray("new"));
            QVERIFY(again(out));

            Watch watch;
            int   asked = 0;
            watch.ask   = [&](const Clash& c) { ++asked; return Reply{c.fromFolder && c.toFolder ? Answer::Merge : Answer::Replace, true}; };
            const auto merged = carryOut(folder, watch);
            QCOMPARE(asked, 2);
            QCOMPARE(g.read("b/dir/same"), QByteArray("new"));
            QCOMPARE(g.there("a/dir"), !move);
            QVERIFY(again(merged));
            QVERIFY(g.clean());
        }
    }
    void forAllAsksOnce() {
        Ground      g;
        QStringList all;
        for (int i = 0; i < 5; ++i) {
            g.write(QStringLiteral("b/%1").arg(i), "old");
            all << g.write(QStringLiteral("a/%1").arg(i), "new");
        }
        Deed once, each;
        each(order(Order::Copy, all, g.path("b")), {Answer::Skip, false});
        once(order(Order::Copy, all, g.path("b")), {Answer::Skip, true});
        QCOMPARE(each.asked, 5);
        QCOMPARE(once.asked, 1);
    }
    void replacingOnesOwnParent() {
        Ground g;
        g.write("x/x/in", "deep");
        const auto before = g.portrait();
        QCOMPARE(act(order(Order::Copy, {g.path("x/x")}, g.path()), {Answer::Replace, false}).troubles.size(), 1);
        QCOMPARE(act(order(Order::Move, {g.path("x/x")}, g.path()), {Answer::Replace, false}).troubles.size(), 1);
        QCOMPARE(g.portrait(), before);
    }
    void deleteStaysInside() {
        Ground g;
        g.everything();
        const auto out = act(order(Order::Delete, {g.path("from")}));
        QCOMPARE(out.troubles, QStringList());
        QVERIFY(!g.there("from"));
        QCOMPARE(g.read("outside/precious.txt"), QByteArray("precious"));
        QFile::link(g.path("outside"), g.path("door"));
        QVERIFY(act(order(Order::Delete, {g.path("door")})).troubles.isEmpty());
        QVERIFY(!g.there("door") && g.there("outside/precious.txt"));
        QElapsedTimer clock;                                   // refused before the whole disk is counted
        clock.start();
        for (const auto& no : {QDir::homePath(), QStringLiteral("/"), QFileInfo(QDir::homePath()).path()})
            for (const auto verb : {Order::Delete, Order::Move, Order::Trash})
                QCOMPARE(act(order(verb, {no}, g.path())).troubles.size(), 1);
        QVERIFY(clock.elapsed() < 2000);
        QVERIFY(QFile::exists(QDir::homePath()));
    }
    void toAnotherDisk() {                                     // the long way of moving, forced
        Ground g;
        g.everything();
        g.folder("to");
        const auto was = Ground::portrait(g.path("from"));
        Watch      watch;
        QStringList told;
        watch.tell = [&](const Trouble& t) { told << t.what; };
        unlock(g, "from");                                     // else its file cannot be taken out of it
        Files::carry(Files::bytes(g.path("from")), Files::bytes(g.path("to/there")), watch);
        QCOMPARE(told, QStringList());
        QVERIFY(!g.there("from"));
        QCOMPARE(QString::fromUtf8(Ground::portrait(g.path("to/there"))).replace("/locked 700", "/locked 500"), QString::fromUtf8(was));
        QVERIFY(g.clean());
    }
    void changedWhileMoved() {
        Ground g;
        g.write("d/a", "a");
        g.write("d/b", "b");
        Watch       watch;
        QStringList told;
        watch.tell = [&](const Trouble& t) { told << t.what; };
        Files::carry(Files::bytes(g.path("d")), Files::bytes(g.path("e")), watch, [&] { g.write("d/a", "a, and more"); g.write("d/late", "late"); });
        QCOMPARE(told.size(), 1);
        QCOMPARE(g.read("d/a"), QByteArray("a, and more"));    // what is not in the copy is still where it was
        QCOMPARE(g.read("d/late"), QByteArray("late"));
        QVERIFY(!g.there("d/b"));
        QCOMPARE(g.read("e/b"), QByteArray("b"));
    }
    void aRealOtherDisk() {
        const auto disk = qEnvironmentVariable("VAULT_OTHER_DISK", QFileInfo("/dev/shm").isWritable() ? "/dev/shm" : "");
        if (disk.isEmpty())
            QSKIP("no other disk to try with (VAULT_OTHER_DISK)");
        Ground        g;
        QTemporaryDir other(disk + "/vault-XXXXXX");
        struct stat   a, b;
        QVERIFY(other.isValid() && ::stat(Files::bytes(g.path()), &a) == 0 && ::stat(Files::bytes(other.path()), &b) == 0 && a.st_dev != b.st_dev);
        g.everything();
        unlock(g, "from");
        const auto was = Ground::portrait(g.path("from"));
        const auto out = act(order(Order::Move, {g.path("from")}, other.path()));
        QCOMPARE(out.troubles, QStringList());
        QVERIFY(!g.there("from"));
        QCOMPARE(Ground::portrait(other.path() + "/from"), was);
        QCOMPARE(undo(out).troubles, QStringList());
        QCOMPARE(Ground::portrait(g.path("from")), was);
        QVERIFY(QDir(other.path()).isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot));
        // A Trash of its own, so nothing is copied to throw it away.
        g.write("small", "small");
        act(order(Order::Copy, {g.path("small")}, other.path()));
        const auto thrown = act(order(Order::Trash, {other.path() + "/small"}));
        QCOMPARE(thrown.troubles, QStringList());
        QVERIFY2(thrown.steps.first().b.contains("/.Trash-" + QByteArray::number(::getuid()) + "/files/") || !qEnvironmentVariableIsSet("VAULT_OTHER_DISK"), thrown.steps.first().b);
        QCOMPARE(undo(thrown).troubles, QStringList());
        QVERIFY(QFile::exists(other.path() + "/small"));
        // More than fits: refused before it begins, and nothing stays when it is found out on the way.
        const auto room = QStorageInfo(other.path()).bytesAvailable();
        if (room > 200'000'000)
            return;
        g.write("large", QByteArray(room + 1'000'000, 'l'));
        QVERIFY(act(order(Order::Copy, {g.path("large")}, other.path())).troubles.value(0).startsWith("There is not enough room"));
        Watch watch;
        bool  full = false;
        try { Files::copy(Files::bytes(g.path("large")), Files::bytes(other.path() + "/large"), watch); } catch (const Trouble& t) { full = t.code == ENOSPC && t.final; }
        QVERIFY(full);
        QCOMPARE(QDir(other.path()).entryList(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot), QStringList{"small"});
    }
    void brokenOffWhileWriting() {                             // the system refuses after 1 MB, as a full disk would
        Ground g;
        g.write("big", QByteArray(5'000'000, 'b'));
        g.write("d/big", QByteArray(5'000'000, 'b'));
        g.folder("to");
        g.write("to/big", "old");
        const auto before = g.portrait();
        rlimit     was;
        ::getrlimit(RLIMIT_FSIZE, &was);
        std::signal(SIGXFSZ, SIG_IGN);
        const rlimit little{1'000'000, was.rlim_max};
        ::setrlimit(RLIMIT_FSIZE, &little);
        const auto file = act(order(Order::Copy, {g.path("big")}, g.path("to")), {Answer::Replace, false});
        ::setrlimit(RLIMIT_FSIZE, &was);
        QCOMPARE(file.troubles.size(), 1);
        QVERIFY(file.steps.isEmpty());
        QCOMPARE(g.portrait(), before);                        // what should be replaced is still there
    }
    void stopped() {
        Ground g;
        g.write("d/big", QByteArray(80'000'000, 'b'));
        g.folder("to");
        const auto before = g.portrait();
        Deed       deed;
        std::thread user([&] {
            while (deed.watch.done == 0)
                std::this_thread::yield();
            deed.watch.stopped = true;
        });
        const auto out = deed(order(Order::Move, {g.path("d")}, g.path("to")));
        deed.watch.done = 1;
        user.join();
        QVERIFY(!out.stopped);                                 // on the same disk there is nothing to stop
        QVERIFY(undo(out).troubles.isEmpty() && g.portrait() == before);

        Deed slow;
        std::thread impatient([&] {
            while (slow.watch.done == 0)
                std::this_thread::yield();
            slow.watch.stopped = true;
        });
        const auto half = slow(order(Order::Copy, {g.path("d")}, g.path("to")));
        slow.watch.done = 1;
        impatient.join();
        QVERIFY(half.stopped && half.steps.isEmpty());
        QCOMPARE(g.portrait(), before);
    }
    void unreadable() {
        if (::geteuid() == 0)
            QSKIP("root may read everything");
        Ground g;
        g.write("d/no", "secret");
        g.write("d/yes", "open");
        ::chmod(Files::bytes(g.path("d/no")), 0);
        g.folder("to");
        const auto out = act(order(Order::Copy, {g.path("d")}, g.path("to")));
        QCOMPARE(out.troubles, QStringList{"“no”: You do not have permission for this."});
        QCOMPARE(g.read("to/d/yes"), QByteArray("open"));
        QVERIFY(!g.there("to/d/no"));
        g.folder("shut");
        ::chmod(Files::bytes(g.path("shut")), 0500);
        QCOMPARE(act(order(Order::Copy, {g.path("d/yes")}, g.path("shut"))).troubles.size(), 1);
        QCOMPARE(act(order(Order::NewFolder, {}, g.path("shut"), {"n"})).troubles.size(), 1);
        ::chmod(Files::bytes(g.path("shut")), 0700);
        QVERIFY(g.clean());
    }
    void tidying() {
        QCOMPARE(Tidy::folderOf("image/png"), "Pictures");
        QCOMPARE(Tidy::folderOf("application/pdf"), "Documents");
        QCOMPARE(Tidy::folderOf("application/vnd.openxmlformats-officedocument.spreadsheetml.sheet"), "Documents");
        QCOMPARE(Tidy::folderOf("application/vnd.oasis.opendocument.text"), "Documents");
        QCOMPARE(Tidy::folderOf("application/vnd.android.package-archive"), "Installers");
        QCOMPARE(Tidy::folderOf("application/zip"), "Archives");
        QCOMPARE(Tidy::folderOf("application/x-compressed-tar"), "Archives");
        QCOMPARE(Tidy::folderOf("text/plain"), "Documents");
        QCOMPARE(Tidy::folderOf("text/x-python"), "Code");
        QCOMPARE(Tidy::folderOf("application/octet-stream"), "Other");

        Ground g;
        for (const auto* name : {"a.png", "b.png", "-rf.pdf", "odd \"one\"\n$HOME.mp3", "film.mkv", "half.iso.crdownload", "fox.zip", "fox.zip.part", ".hidden.png", "plain"})
            g.write(QStringLiteral("d/") + name, name);
        g.write("d/Own/inside.png", "inside");
        g.write("d/Pictures/a.png", "older");                  // the name is taken there
        QFile::link("a.png", g.path("d/link.png"));
        const auto was  = Ground::portrait(g.path("d"));
        const auto now  = QDateTime::currentDateTime(), soon = now.addSecs(2 * Tidy::settles);
        QVERIFY(Tidy::plan(g.path("d"), Tidy::By::Kind, 0, now).isEmpty());               // all of it may still be written
        QVERIFY(Tidy::plan(g.path("d"), Tidy::By::Kind, 7, now.addDays(6)).isEmpty());
        QCOMPARE(Tidy::plan(g.path("d"), Tidy::By::Kind, 7, now.addDays(8)).size(), 6);
        const auto plan = Tidy::plan(g.path("d"), Tidy::By::Kind, 0, soon);
        QStringList what, folders;
        for (const auto& f : plan) {
            what << f.path;
            folders << f.folder;
        }
        QCOMPARE(folders, (QStringList{"Documents", "Movies", "Music", "Other", "Pictures", "Pictures"}));
        QCOMPARE(Tidy::plan(g.path("d"), Tidy::By::KindAndYear, 0, soon).first().folder, QString::number(now.date().year()) + "/Documents");

        // All of it, and back with Undo.
        const auto done = act(order(Order::Tidy, what, g.path("d"), folders));
        QCOMPARE(done.troubles, QStringList());
        QCOMPARE(done.made.size(), 6);
        QCOMPARE(g.read("d/Pictures/a.png"), "older");
        QCOMPARE(g.read("d/Pictures/a 2.png"), "a.png");
        QVERIFY(g.there("d/fox.zip") && g.there("d/half.iso.crdownload") && g.there("d/link.png") && !g.there("d/film.mkv"));
        QCOMPARE(undo(done).troubles, QStringList());
        QCOMPARE(Ground::apart(Ground::portrait(g.path("d")), was), QString());

        // Again, and back from what is written down: that is all there is after a restart.
        QCOMPARE(act(order(Order::Tidy, what, g.path("d"), folders)).troubles, QStringList());
        const auto marks = Tidy::Record(Tidy::Record::usual()).marks();
        QCOMPARE(std::count_if(marks.begin(), marks.end(), [](const auto& m) { return !m.folder; }), 6);
        QCOMPARE(act(order(Order::Untidy, {})).troubles, QStringList());
        QCOMPARE(Ground::apart(Ground::portrait(g.path("d")), was), QString());
        QVERIFY(Tidy::Record(Tidy::Record::usual()).marks().isEmpty());

        // What has come since stays where it is, and a place that is taken is not written over.
        QCOMPARE(act(order(Order::Tidy, what, g.path("d"), folders)).troubles, QStringList());
        g.write("d/Music/mine.mp3", "mine");
        g.write("d/b.png", "another b");
        act(order(Order::Untidy, {}));
        QCOMPARE(g.read("d/Music/mine.mp3"), "mine");
        QCOMPARE(g.read("d/b.png"), "another b");
        QCOMPARE(g.read("d/Pictures/b.png"), "b.png");
        QVERIFY(!g.there("d/Movies") && g.there("d/film.mkv"));
        QVERIFY(g.clean());

        // A file that went away in the meantime is one trouble, and the others move.
        g.write("e/x.png", "x");
        const auto some = act(order(Order::Tidy, {g.path("e/gone.png"), g.path("e/x.png")}, g.path("e"), {"Pictures", "Pictures"}));
        QCOMPARE(some.troubles.size(), 1);
        QCOMPARE(g.read("e/Pictures/x.png"), "x");
    }
};

QTEST_GUILESS_MAIN(FilesTest)
#include "files_test.moc"
