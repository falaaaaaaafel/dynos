// Names, tags, permissions, the Trash, and undoing all of it.
#include "Ground.hpp"

#include <QElapsedTimer>
#include <QRandomGenerator>

class DeedsTest : public QObject {
    Q_OBJECT

  private slots:
    void renaming() {
        Ground g;
        for (const auto* n : {"1", "2", "3", "free"})
            g.write(n, n);
        const auto before = g.portrait();
        const auto run    = [&](const QStringList& from, const QStringList& to) {
            QStringList paths;
            for (const auto& f : from)
                paths << g.path(f);
            return act(order(Order::Rename, paths, {}, to));
        };
        auto out = run({"1", "2", "3"}, {"2", "3", "4"});      // one after the other
        QCOMPARE(g.read("2") + g.read("3") + g.read("4"), QByteArray("123"));
        QVERIFY(undo(out).troubles.isEmpty() && g.portrait() == before);
        out = run({"1", "2", "3"}, {"2", "3", "1"});           // in a circle
        QCOMPARE(g.read("2") + g.read("3") + g.read("1"), QByteArray("123"));
        const auto back = undo(out);
        QVERIFY(back.troubles.isEmpty() && g.portrait() == before);
        QVERIFY(undo(back).troubles.isEmpty());
        QCOMPARE(g.read("2") + g.read("3") + g.read("1"), QByteArray("123"));
        QVERIFY(undo(out).troubles.isEmpty());
        QCOMPARE(run({"1"}, {"free"}).troubles.size(), 1);     // never over another
        QCOMPARE(run({"1"}, {"a/b"}).troubles.size(), 1);
        QCOMPARE(run({"1"}, {""}).troubles.size(), 1);
        QCOMPARE(g.portrait(), before);
        g.write("name", "case");
        QVERIFY(run({"name"}, {"Name"}).troubles.isEmpty());
        QVERIFY(QDir(g.path()).entryList(QDir::Files).contains("Name"));
        QVERIFY(g.clean());
    }
    void newThings() {
        Ground g;
        g.write("a", "a");
        g.write("b", "b");
        const auto before = g.portrait();
        auto       out    = act(order(Order::NewFolder, {g.path("a"), g.path("b")}, g.path(), {"New Folder"}));
        QCOMPARE(g.read("New Folder/a") + g.read("New Folder/b"), QByteArray("ab"));
        auto back = undo(out);
        QCOMPARE(g.portrait(), before);
        QVERIFY(undo(back).troubles.isEmpty() && g.there("New Folder/a"));
        undo(out);
        act(order(Order::NewFolder, {}, g.path(), {"n"}));
        QCOMPARE(act(order(Order::NewFolder, {}, g.path(), {"n"})).made, QStringList{g.path("n 2")});
        QCOMPARE(act(order(Order::NewFile, {}, g.path(), {"t.txt"})).made, QStringList{g.path("t.txt")});
        QCOMPARE(act(order(Order::NewFile, {g.path("a")}, g.path(), {"t.txt"})).made, QStringList{g.path("t 2.txt")});
        QCOMPARE(g.read("t 2.txt"), QByteArray("a"));
        act(order(Order::Link, {g.path("a")}, g.path()));
        QCOMPARE(QFileInfo(g.path("a link")).symLinkTarget(), g.path("a"));
    }
    void permissions() {
        Ground g;
        g.write("a");
        ::chmod(Files::bytes(g.path("a")), 0644);
        const auto out = act(order(Order::Allow, {g.path("a")}, {}, {}, {{"mode", 0600}}));
        struct stat s;
        QVERIFY(Files::look(Files::bytes(g.path("a")), &s) && (s.st_mode & 0777) == 0600);
        undo(out);
        QVERIFY(Files::look(Files::bytes(g.path("a")), &s) && (s.st_mode & 0777) == 0644);
    }
    void tags() {
        Ground g;
        g.write("a");
        if (!Tags::set(g.path("a"), {"Red"}).isEmpty())
            QSKIP("no attributes on this disk");
        const auto out = act(order(Order::Tag, {g.path("a")}, {}, {}, {{"add", "Blue"}}));
        QCOMPARE(Tags::of(g.path("a")), (QStringList{"Red", "Blue"}));
        undo(out);
        QCOMPARE(Tags::of(g.path("a")), QStringList{"Red"});
        act(order(Order::Tag, {g.path("a")}, {}, {}, {{"drop", "Red"}}));
        QCOMPARE(Tags::of(g.path("a")), QStringList());
        Tags::set(g.path("a"), {"with, comma", "  spaces  ", "", "é"});
        QCOMPARE(Tags::of(g.path("a")), (QStringList{"with comma", "spaces", "é"}));
    }

    void many() {                                              // ten thousand chosen files begin at once, and none is named twice
        Ground      g;
        QStringList what;
        for (int i = 0; i < 10'000; ++i)
            what << g.path("from/file " + QString::number(i));
        what << g.path("from/file 1") << g.path("from/file 2/inside");
        for (const auto& p : {what[0], what[1], what[2]})
            QVERIFY(QDir().mkpath(p));
        QElapsedTimer clock;
        clock.start();
        const auto out = act(order(Order::Trash, what));
        qInfo() << clock.elapsed() << "ms for ten thousand names";
        QCOMPARE(out.steps.size(), 3);
        QCOMPARE(out.troubles.size(), 9997);                   // the others were never there
        QVERIFY(act(order(Order::EmptyTrash, {})).troubles.isEmpty());
    }

    void trash() {
        Ground g;
        g.everything();
        const auto before = g.portrait();
        const auto path   = g.path("from/" + NASTY);
        const auto out    = act(order(Order::Trash, {path}));
        QCOMPARE(out.troubles, QStringList());
        const auto held = out.steps.first().b;
        QVERIFY(held.startsWith(Files::bytes(qEnvironmentVariable("XDG_DATA_HOME") + "/Trash/files/")));
        QFile note(qEnvironmentVariable("XDG_DATA_HOME") + "/Trash/info/" + Files::text(Files::name(held)) + ".trashinfo");
        QVERIFY(note.open(QIODevice::ReadOnly));
        const auto lines = note.readAll().split('\n');
        QCOMPARE(lines[0], QByteArray("[Trash Info]"));
        QCOMPARE(QUrl::fromPercentEncoding(lines[1].mid(5)), path);
        QVERIFY(QRegularExpression("^DeletionDate=\\d{4}-\\d\\d-\\d\\dT\\d\\d:\\d\\d:\\d\\d$").match(QString::fromLatin1(lines[2])).hasMatch());
        QCOMPARE(Trash::item(held).origin, path);
        QCOMPARE(act(order(Order::Restore, {Files::text(held)})).troubles, QStringList());
        QCOMPARE(g.portrait(), before);
        QVERIFY(!note.exists() && Trash::all().isEmpty());

        // Dragged out to another folder: the note goes too, and undone it is in the Trash again.
        g.write("drag.txt", "drag");
        const auto thrownAway = act(order(Order::Trash, {g.path("drag.txt")}));
        const auto dragged    = act(order(Order::Move, {Files::text(thrownAway.steps.first().b)}, g.folder("elsewhere")));
        QVERIFY(Trash::all().isEmpty() && g.read("elsewhere/drag.txt") == "drag");
        QVERIFY(QDir(qEnvironmentVariable("XDG_DATA_HOME") + "/Trash/info").isEmpty());
        QVERIFY(undo(dragged).troubles.isEmpty());
        QCOMPARE(Trash::all().size(), 1);
        QCOMPARE(Trash::all().first().origin, g.path("elsewhere/drag.txt"));
        QVERIFY(act(order(Order::EmptyTrash, {})).troubles.isEmpty());

        // The same name three times, and each comes back as what it was.
        QList<Outcome> thrown;
        for (const auto* what : {"one", "two", "three"}) {
            g.write("same.txt", what);
            thrown << act(order(Order::Trash, {g.path("same.txt")}));
        }
        QCOMPARE(Trash::all().size(), 3);
        for (int i = 2; i >= 0; --i) {
            QVERIFY(undo(thrown[i]).troubles.isEmpty());
            QCOMPARE(g.read("same.txt"), QByteArray(i == 0 ? "one" : i == 1 ? "two" : "three"));
            QFile::remove(g.path("same.txt"));
        }
        // A folder that nobody may write to, as the ones that Go keeps.
        g.write("module/file", "code");
        ::chmod(Files::bytes(g.path("module")), 0555);
        const auto locked = act(order(Order::Trash, {g.path("module")}));
        QCOMPARE(locked.troubles, QStringList());
        QVERIFY(!g.there("module") && undo(locked).troubles.isEmpty() && g.read("module/file") == "code");
        struct stat s;
        QVERIFY(Files::look(Files::bytes(g.path("module")), &s) && (s.st_mode & 0777) == 0555);
        ::chmod(Files::bytes(g.path("module")), 0755);
        // Its folder is gone, or its place is taken.
        g.write("gone/f", "f");
        const auto lost = act(order(Order::Trash, {g.path("gone/f")}));
        QDir().rmdir(g.path("gone"));
        QVERIFY(undo(lost).troubles.isEmpty() && g.read("gone/f") == "f");
        const auto twice = act(order(Order::Trash, {g.path("gone/f")}));
        g.write("gone/f", "new");
        QCOMPARE(undo(twice).troubles.size(), 1);
        QCOMPARE(g.read("gone/f"), QByteArray("new"));
        QCOMPARE(act(order(Order::Restore, {Files::text(twice.steps.first().b)}), {Answer::KeepBoth, false}).made, QStringList{g.path("gone/f 2")});

        act(order(Order::Trash, {g.path("from")}));            // with a locked folder and a link that leads out
        QVERIFY(act(order(Order::EmptyTrash, {})).troubles.isEmpty());
        QVERIFY(Trash::all().isEmpty());
        QVERIFY(QDir(qEnvironmentVariable("XDG_DATA_HOME") + "/Trash/info").isEmpty(QDir::AllEntries | QDir::Hidden | QDir::NoDotAndDotDot));
        QCOMPARE(g.read("outside/precious.txt"), QByteArray("precious"));
        QCOMPARE(act(order(Order::Trash, {QDir::homePath()})).troubles.size(), 1);
        QCOMPARE(act(order(Order::Trash, {g.path("never was")})).troubles.size(), 1);
        const QString longest(255, 'n');
        g.write(longest);
        const auto big = act(order(Order::Trash, {g.path(longest)}));
        QVERIFY(big.troubles.isEmpty() && undo(big).troubles.isEmpty() && g.there(longest));
    }

    // Anything at all, and then all of it undone: everything must be as it was. And redone, as it was in between.
    void anythingAndBack() {
        const auto seed = qEnvironmentVariableIntValue("VAULT_SEED") ? qEnvironmentVariableIntValue("VAULT_SEED") : int(QRandomGenerator::global()->bounded(1, 1 << 30));
        qInfo("seed %d", seed);
        QRandomGenerator dice(seed);
        for (int round = 0; round < 6; ++round) {
            Ground g;
            for (int i = 0; i < 25; ++i)
                g.write(QStringLiteral("%1/%2/%3").arg(dice.bounded(3)).arg(dice.bounded(3)).arg(dice.bounded(4)), QByteArray::number(i));
            const auto     before = g.portrait();
            QList<Outcome> done;
            const auto     any = [&](bool folders) {
                QStringList  all{g.path()};
                QDirIterator it(g.path(), QDir::AllEntries | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
                while (it.hasNext())
                    if (const auto p = it.next(); !folders || QFileInfo(p).isDir())
                        all << p;
                if (!folders && all.size() > 1)
                    all.removeFirst();
                return all[dice.bounded(all.size())];
            };
            for (int i = 0; i < 40; ++i) {
                const auto  answer = QList<Answer>{Answer::Replace, Answer::KeepBoth, Answer::Skip, Answer::Merge}[dice.bounded(4)];
                QStringList what{any(false), any(false), any(false)};
                const auto  into = any(true);
                switch (dice.bounded(7)) {
                    case 0: done << act(order(Order::Copy, what, into), {answer, dice.bounded(2) == 0}); break;
                    case 1: done << act(order(Order::Move, what, into), {answer, dice.bounded(2) == 0}); break;
                    case 2: done << act(order(Order::Trash, {what[0]})); break;
                    case 3: done << act(order(Order::Duplicate, {what[0]})); break;
                    case 4: done << act(order(Order::NewFolder, {what[0]}, into, {"n"}), {answer, false}); break;
                    case 5: done << act(order(Order::Rename, {what[0]}, {}, {QString::number(dice.bounded(5))})); break;
                    case 6: done << act(order(Order::Tag, what, {}, {}, {{"add", "Red"}})); break;
                }
            }
            const auto     after = g.portrait();
            QList<Outcome> undone;
            for (auto it = done.crbegin(); it != done.crend(); ++it) {
                undone << undo(*it);
                QCOMPARE(undone.last().troubles, QStringList());
            }
            QCOMPARE(Ground::apart(g.portrait(), before), QString());
            for (auto it = undone.crbegin(); it != undone.crend(); ++it)
                QCOMPARE(undo(*it).troubles, QStringList());
            QCOMPARE(Ground::apart(g.portrait(), after), QString());
            QVERIFY(g.clean());
        }
    }
};

QTEST_GUILESS_MAIN(DeedsTest)
#include "deeds_test.moc"
