// What is around the files in a window: menus, headings, the sidebar, questions, running jobs, and files that come from
// other programs.
#include "../../common/tests/Again.hpp"
#include "Stage.hpp"

#include <QMimeData>
#include <QSignalSpy>
#include <QtEndian>

class WindowTest : public QObject {
    Q_OBJECT
    Stage&  s;
    Ground& g;

    // Asked where Menus.js and Deeds.js are known.
    QVariant inside(const QString& what) {
        auto*          part = s.ask("space").value<QQuickItem*>()->childItems().first();
        QQmlExpression e(qmlContext(part), part, what);
        const auto     v = e.evaluate();
        if (e.hasError())
            s.warnings << e.error().toString();
        return v;
    }
    bool sheet() { return s.ask("space.frame.sheets").toBool(); }

  public:
    explicit WindowTest(Stage& stage) : s(stage), g(stage.ground) {}

  private slots:
    void initTestCase() {                                      // programs that are not here
        const auto put = [&](const QString& name, const QByteArray& lines) { QFile::setPermissions(g.write("../bin/" + name, "#!/bin/sh\n" + lines), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner); };
        put("magick", "for out in \"$@\"; do :; done\nprintf converted > \"${out#*:}\"\n");
        qputenv("PATH", Files::bytes(g.path("../bin")) + ':' + qgetenv("PATH"));
    }
    void cleanup() {
        s.stop();
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }

    void everyEntryDoesSomething() {
        s.open(s.set("a", {"Box/", "a.txt", "b.zip"}), 3);
        const auto wrong = inside(R"JS((() => {
            const wrong = [], keys = {}, w = { picks: 2, folder: "/a", entries: [{ tags: [], name: "a.txt" }], folders: true, archives: true, converts: true, formats: ["zip"], templates: [{ path: "/t", name: "t" }], colours: vault.colours(), terminal: true, airdrop: true, prints: true, tidies: true, downloads: true, tabs: 2, canPaste: true, search: true }
            const walk = (items, bar) => { for (const i of items) {
                if (i.items) walk(i.items, bar)
                else if (i.dots) walk(i.dots)
                else if (i.line || i.heading) continue
                else if (!Deeds.ACTS[i.id.indexOf(":") < 0 ? i.id : i.id.slice(0, i.id.indexOf(":"))]) wrong.push("nobody does " + i.id)
                for (const k of bar ? [i.key, i.also] : []) if (k) { if (keys[k]) wrong.push(k + " twice"); keys[k] = true }
            } }
            for (const m of Menus.all(w)) walk(m.items, true)
            const app = [{ id: "x", name: "X", standard: true }, { id: "y", name: "Y" }]
            for (const s of [w, Object.assign({}, w, { picks: 1 }), Object.assign({}, w, { folders: false }), Object.assign({}, w, { trash: true })]) { walk(Menus.chosen(s, app)); walk(Menus.space(s)) }
            walk(Menus.heads([]))
            // What a menu says about a key is what the key does.
            const bar = Menus.all(w), says = items => items.forEach(i => { if (i.key && i.key !== "Space" && i.key !== "↩") { const real = Menus.find(bar, i.key); if (!real || real.id !== i.id) wrong.push(i.label + " is not on " + i.key) } })
            says(Menus.chosen(w, app)); says(Menus.space(w))
            return wrong.join("\n")
        })())JS").toString();
        QCOMPARE(wrong, QString());
    }
    // A shortcut that the desktop keeps for itself never arrives here, unless it does the same there.
    void nothingOfTheDesktop() {
        QFile list(QStringLiteral(DYNOS_SHELL "/menus/Shortcuts.js"));
        QVERIFY(list.open(QIODevice::ReadOnly));
        QStringList taken;
        static const QRegularExpression row(QStringLiteral("\\[\"[^\"]+\", \"([^\"]+)\", \"SUPER[^\"]*\"\\]"));
        for (auto it = row.globalMatch(QString::fromUtf8(list.readAll())); it.hasNext();)
            taken << it.next().captured(1);
        QVERIFY(taken.contains("⌥⌘C"));
        for (const auto& same : {"⌃⌘F", "⌘M"})
            taken.removeAll(QString::fromUtf8(same));
        s.open(s.set("a", {"a.txt"}), 1);
        const auto ours = inside("(() => { const all = []; for (const m of Menus.all(space.now)) for (const i of m.items) for (const k of [i.key, i.also]) if (k) all.push(k); return all })()").toStringList();
        QVERIFY(ours.size() > 30);
        for (const auto& k : ours)
            QVERIFY2(!taken.contains(k), qPrintable(k));
    }
    void contextMenu() {
        s.open(s.set("b", {"a.txt", "b.txt"}), 2);
        s.click(s.spot("a.txt"), Qt::RightButton);
        QTest::qWait(200);
        s.click("Duplicate");
        s.settled();
        QCOMPARE(s.names("b"), (QStringList{"a copy.txt", "a.txt", "b.txt"}));
        QTRY_VERIFY(!sheet());
        s.click(s.spot("b.txt"), Qt::RightButton);
        QTest::qWait(200);
        s.click("Tags");
        QTest::qWait(300);
        QVERIFY(s.picture("submenu"));
        s.click("Green");
        s.settled();
        if (Tags::set(g.path("b/a.txt"), {"Red"}).isEmpty())   // some disks have none
            QCOMPARE(Tags::of(g.path("b/b.txt")), QStringList{"Green"});
        s.click(QPoint(700, 480), Qt::RightButton);            // on nothing
        QTest::qWait(200);
        QCOMPARE(s.ask("space.pane.list.picks").toInt(), 0);
        s.click("New Folder");
        s.settled();
        QVERIFY(g.there("b/New Folder"));
    }
    void dots() {                                              // the colors in the menu of a file
        s.open(s.set("dots", {"a.txt"}), 1);
        s.ask("space.pane.list.pick(0)");
        const auto items = s.ask("JSON.stringify(space.actions())").toString();
        QVERIFY(items.contains("\"dots\""));
        s.ask("space.run('tag:Blue')");
        s.settled();
        if (Tags::set(g.path("dots/a.txt"), {"Blue"}).isEmpty())
            QVERIFY(s.ask("JSON.stringify(space.actions())").toString().contains("\"on\":true"));
    }
    void infoHasItsOwnWindow() {
        s.open(s.set("info", {"a.txt", "b.txt"}), 2);
        s.ask("space.pane.list.pickAll()");
        s.key(Qt::Key_I, Qt::ControlModifier);
        QTRY_COMPARE(s.ask("app.notes.length").toInt(), 2);
        QVERIFY(!s.ask("space.inspector").toBool());
        QTRY_COMPARE(s.ask("app.notes.map(n => n.title).sort().join()").toString(), QString("a.txt Info,b.txt Info"));
        s.ask("app.notes[0].close()");
        QTRY_COMPARE(s.ask("app.notes.length").toInt(), 1);
        s.ask("app.about(app.notes[0].path)");                 // the one that is there comes forward
        QCOMPARE(s.ask("app.notes.length").toInt(), 1);
    }
    void bars() {                                              // both are off until somebody asks for them
        s.open(s.set("bars", {"a.txt"}), 1);
        const auto height = [&] { return s.ask("space.pane.height").toReal(); };
        const auto all    = height();
        s.ask("space.run('path-bar')");
        QVERIFY(height() < all);
        const auto one = height();
        s.ask("space.run('status-bar')");
        QVERIFY(height() < one);
        s.ask("space.run('path-bar')");
        s.ask("space.run('status-bar')");
        QCOMPARE(height(), all);
    }
    void titleOfASearch() {
        s.open(s.set("find", {"a.txt"}), 1);
        s.ask("space.find()");
        s.ask("space.search({ text: 'a' })");
        QTRY_COMPARE(s.ask("space.title(space.pane)").toString(), QString("Searching “find”"));
    }
    void headings() {
        s.set("c", {"b.txt", "c.txt"});
        g.write("c/a.txt", QByteArray(5000, 'x'));
        s.open(g.path("c"), 3, "list");
        s.click("Size");
        QCOMPARE(s.ask("space.pane.list.get(0).name").toString(), "a.txt");
        s.click("Size");
        QCOMPARE(s.ask("space.pane.list.get(2).name").toString(), "a.txt");
        const auto width = [&] { return s.ask("space.pane.options.columns.find(c => c.id === 'size').width").toInt(); };
        const int  was   = width();
        const auto line  = s.ask("(() => { const p = space.pane.mapToItem(null, space.pane.width - 8 - 150 - 80, space.pane.above + 12); return Qt.point(p.x, p.y) })()").toPointF().toPoint();
        s.pull(line, line - QPoint(60, 0));                    // wider by as much as the pointer went
        QCOMPARE(width(), was + 60);
        s.click(s.word("Kind"), Qt::RightButton);
        QTest::qWait(200);
        s.click("Tags");
        QCOMPARE(s.ask("space.pane.options.columns.length").toInt(), 4);
        s.ask("space.run('column:tags')");
        QCOMPARE(s.ask("space.pane.options.columns.length").toInt(), 3);
    }
    void sidebar() {
        s.open(s.set("d", {"Plans/", "Bills/", "a.txt"}), 3);
        const auto row = [&](const QString& name) { return s.word(name, s.ask("space.sidebarItem").value<QQuickItem*>()); };
        const auto favourites = [&] { return s.ask("vault.places.sections[1].rows.map(r => r.name)").toStringList(); };
        s.click("Downloads");
        QCOMPARE(s.ask("space.pane.location").toString(), QDir::homePath() + "/Downloads");
        s.key(Qt::Key_BracketLeft, cmd);
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 3);
        const auto between = [&](const QString& name) { return row(name) - QPoint(0, 14); }; // its upper edge
        s.pull(s.spot("Plans"), between("Documents"));
        QCOMPARE(favourites().indexOf("Plans"), favourites().indexOf("Documents") - 1);
        QVERIFY(g.there("d/Plans"));                           // only shown there, not moved
        QVERIFY(s.picture("favourites"));
        s.pull(row("Plans"), row("Pictures"));
        QVERIFY(favourites().indexOf("Plans") > favourites().indexOf("Downloads"));
        QTest::qWait(700);
        s.pull(s.spot("a.txt"), row("Plans"));                 // a file into the folder behind the row
        s.settled();
        QCOMPARE(s.names("d/Plans"), QStringList{"a.txt"});
        s.click(row("Plans"), Qt::RightButton);
        QTest::qWait(200);
        s.click("Remove from Sidebar");
        QVERIFY(!favourites().contains("Plans"));
        s.click("Tags");                                       // folds the section away
        QVERIFY(row("Orange").x() < 0);
        s.click("Tags");
        QTest::qWait(700);
        s.pull(s.spot("Bills"), row("Trash"));
        s.settled();
        QCOMPARE(s.names("d"), QStringList{"Plans"});
    }
    void fromOtherPrograms() {
        s.open(s.set("e", {"Box/"}), 1);
        s.set("e2", {"a b.txt"});
        QMimeData data;
        data.setUrls({QUrl::fromLocalFile(g.path("e2/a b.txt"))});
        const auto at = s.spot("Box");
        QDragEnterEvent enter(at, Qt::CopyAction, &data, Qt::LeftButton, {});
        QCoreApplication::sendEvent(s.window(), &enter);
        QDragMoveEvent move(at, Qt::CopyAction, &data, Qt::LeftButton, {});
        QCoreApplication::sendEvent(s.window(), &move);
        QCOMPARE(s.ask("space.hand.over.path").toString(), g.path("e/Box"));
        QDropEvent drop(at, Qt::CopyAction, &data, Qt::LeftButton, {});
        QCoreApplication::sendEvent(s.window(), &drop);
        QVERIFY(drop.isAccepted());
        s.settled();
        QCOMPARE(s.names("e/Box"), QStringList{"a b.txt"});
        QVERIFY(g.there("e2/a b.txt"));
    }
    // Out of the window the desktop carries them, and the window never hears that the button was let go.
    void toOtherPrograms() {
        s.open(s.set("out", {"a.txt", "b.txt"}), 2);
        const auto from = s.spot("a.txt");
        QSignalSpy held(s.ask("space.hand").value<QObject*>(), SIGNAL(heldChanged()));
        QTest::mousePress(s.window(), Qt::LeftButton, {}, from);
        for (const int x : {from.x() - 20, from.x() - 60, -4, -12, -20, -28, -36, -44}) { // the last ones come while the picture is taken
            QTest::mouseMove(s.window(), {x, from.y()});
            QTest::qWait(x < 0 ? 1 : 16);
        }
        QTest::qWait(200);
        QCOMPARE(held.count(), 2);                             // lifted once, and handed on once
        s.click(s.spot("b.txt"));                              // the next click counts
        QCOMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("out/b.txt")});
    }
    void runningJobs() {
        s.set("f", {"In/"});
        g.write("f/large.bin", QByteArray(400'000'000, 'x'));
        s.open(g.path("f"), 2);
        auto* job = s.vault().jobs()->start("compress", {g.path("f/large.bin")}, g.path("f/In"), {"large"}, {{"format", "tar.gz"}});
        QTRY_VERIFY(!s.ask("space.lasting").toList().isEmpty());
        s.ask("space.showJobs(900, 52)");
        job->pause(true);
        QVERIFY(s.picture("jobs"));
        QTest::qWait(300);
        QVERIFY(s.vault().jobs()->busy());
        job->pause(false);
        job->stop();
        s.settled();
        QCOMPARE(s.names("f/In"), QStringList());
        QFile::remove(g.path("f/large.bin"));
    }
    void converts() {
        s.set("g", {"note.txt"});
        QImage(40, 40, QImage::Format_RGB32).save(g.path("g/red.png"));
        s.open(g.path("g"), 2);
        s.type("re");
        s.key(Qt::Key_K, cmd | shift);
        QTest::qWait(300);
        s.click("WebP");
        QVERIFY(s.picture("convert-ready"));
        s.click("Convert");
        s.settled();
        QCOMPARE(s.names("g"), (QStringList{"note.txt", "red.png", "red.webp"}));
        QCOMPARE(g.read("g/red.webp"), "converted");
        s.key(Qt::Key_Z, cmd);
        s.settled();
        QCOMPARE(s.names("g"), (QStringList{"note.txt", "red.png"}));
    }
    void questions() {
        s.open(s.set("h", {"Deep/er/x.txt", "y.txt"}), 2);
        s.key(Qt::Key_G, cmd | shift);
        QTest::qWait(200);
        s.key(Qt::Key_A, cmd);
        for (const auto c : g.path("h/Deep/er/x.txt"))
            QTest::keyClick(s.window(), c.toLatin1());
        QVERIFY(s.picture("go-to"));
        s.key(Qt::Key_Return);
        QTRY_COMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("h/Deep/er/x.txt")});
        s.key(Qt::Key_K, cmd);
        QTest::qWait(200);
        s.key(Qt::Key_A, cmd);
        s.type("http://nowhere");
        s.key(Qt::Key_Return);
        QTest::qWait(300);
        QVERIFY(sheet() && s.word("This did not work").x() > 0);
        s.key(Qt::Key_Return);
        QTRY_VERIFY(!sheet());
        // A search that is kept, and opened from the sidebar.
        s.key(Qt::Key_BracketLeft, cmd);
        s.key(Qt::Key_F, cmd);
        s.type("x.t");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 1);
        s.key(Qt::Key_Return);
        s.key(Qt::Key_S, cmd);
        QTest::qWait(200);
        s.key(Qt::Key_Return);
        QTRY_COMPARE(s.ask("vault.places.sections.find(p => p.id === 'searches').rows.map(r => r.name)").toStringList(), QStringList{"x.t"});
        s.key(Qt::Key_Escape);
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("h"));
        s.click("x.t");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 1);
        QVERIFY(s.ask("space.bar.searching").toBool());
    }
    void plays() {
        s.set("k", {});
        const auto number = [](quint32 n) { n = qToLittleEndian(n); return QByteArray(reinterpret_cast<const char*>(&n), 4); };
        const QByteArray silence(48000, '\0');                 // a second of nothing, 24 kHz, one channel, 16 bits
        const auto wave = "RIFF" + number(36 + silence.size()) + "WAVEfmt " + number(16) + QByteArray("\1\0\1\0", 4) + number(24000) + number(48000) + QByteArray("\2\0\20\0", 4) + "data" + number(silence.size()) + silence;
        g.write("k/silence.wav", wave);
        g.write("k/two.wav", wave);
        s.open(g.path("k"), 2);
        s.click(s.spot("silence.wav"));
        s.key(Qt::Key_Space);
        QTest::qWait(500);
        s.click(s.middle(s.seek([](QQuickItem* i) { return i->property("hint").toString() == "Play"; })));
        const auto player = [](QQuickItem* i) { return i->property("item").value<QObject*>() && i->property("source").toString().endsWith("Player.qml"); };
        if (!QTest::qWaitFor([&] { return s.seek(player); }, 5000)) {
            s.warnings.clear();
            QSKIP("no QtMultimedia here");
        }
        QTRY_COMPARE_WITH_TIMEOUT(s.word("0:01").x() > 0, true, 5000); // as long as it is
        QVERIFY(s.picture("plays"));
        s.key(Qt::Key_Right);                                  // the next one waits to be asked
        QTRY_VERIFY(!s.seek(player));
        QTRY_VERIFY(s.word("two.wav").x() > 0);
        s.key(Qt::Key_Space);
        QTRY_VERIFY(!sheet());
    }
    void remembers() {
        s.open(s.set("i", {"a.txt"}), 1, "list");
        s.key(Qt::Key_S, cmd | option);
        s.stop();
        s.start({g.path("i")});
        QCOMPARE(s.ask("space.pane.view").toString(), "list");
        QVERIFY(!s.ask("frame.sideShown").toBool());
        s.key(Qt::Key_S, cmd | option);
        QTRY_VERIFY(s.ask("frame.sideShown").toBool());
    }
    void backAfterARestart() {
        const Again again(g.path("../again"));
        const auto  one = s.set("r1", {"in/", "a.txt"}), two = s.set("r2", {"b.txt"});
        s.start({one});
        QVERIFY(s.desk().before().isEmpty());
        s.ask("space.newTab('" + two + "')");
        s.ask("space.newTab('" + one + "/in')");
        s.ask("space.page.part('" + one + "')");
        s.ask("space.tab = 1");
        s.ask("newWindow('" + two + "')");
        const auto holds = QStringLiteral(R"([{"tab":1,"tabs":[["%1"],["%2"],["%1/in","%1"]]},{"tab":0,"tabs":[["%2"]]}])").arg(one, two).toUtf8();
        QTRY_COMPARE_WITH_TIMEOUT(QJsonDocument(again.kept()).toJson(QJsonDocument::Compact), holds, 5000);
        QCOMPARE(QFile::permissions(QFileInfo(again.file()).path()) & (QFile::ReadGroup | QFile::ReadOther), QFile::Permissions());
        QVERIFY(again.begins());
        s.stop();
        QVERIFY(!QFile::exists(again.file()));                 // quit while the session goes on: nothing is left of it
        s.start({});
        QVERIFY(!qEnvironmentVariableIsSet("DYNOS_REOPEN"));   // what is started from here is not opened again
        QCOMPARE(s.windows().size(), 2);
        QCOMPARE(s.ask("space.tabs.count").toInt(), 3);
        QCOMPARE(s.ask("space.tab").toInt(), 1);
        QCOMPARE(s.ask("space.location").toString(), two);
        QCOMPARE(s.ask("space.location", s.windows()[1]).toString(), two);
        QTRY_COMPARE_WITH_TIMEOUT(QJsonDocument(again.kept()).toJson(QJsonDocument::Compact), holds, 5000);
        again.ends(true);                                      // windows that close now say nothing about what the user wants
        s.ask("space.closeTab(0)");
        QTest::qWait(1300);
        QCOMPARE(QJsonDocument(again.kept()).toJson(QJsonDocument::Compact), holds);
        s.stop();
        QVERIFY(QFile::exists(again.file()));
    }
    void searchIsOverAfterARestart() {
        const Again again(g.path("../again2"));
        s.open(s.set("s1", {"a.txt", "b.txt"}), 2);
        s.ask("space.pane.go('search:x')");
        QTRY_COMPARE_WITH_TIMEOUT(again.kept().size(), 1, 5000);
        QCOMPARE(again.kept()[0].toObject()["tabs"].toArray()[0].toArray()[0].toString(), g.path("s1"));
    }
    void calm() {                                              // nothing swings, and everything still works
        const auto folder = s.set("j", {"Box/", "a.txt", "b.txt"});
        s.start({folder}, false, true);
        s.ask("space.run('view:icons')");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 3);
        QTest::qWait(50);
        s.pull(s.spot("a.txt"), s.spot("Box"));
        s.settled();
        QCOMPARE(s.names("j/Box"), QStringList{"a.txt"});
        QTRY_VERIFY(!s.ask("space.hand.held").toBool());
        s.type("b.");
        s.key(Qt::Key_Backspace, cmd);
        s.settled();
        QCOMPARE(s.names("j"), QStringList{"Box"});
    }
};

int main(int argc, char** argv) { return onStage<WindowTest>(argc, argv); }
#include "window_test.moc"
