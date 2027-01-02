// The app as a whole: what the keys, the mouse and the menus do to real files.
#include "../core/Tidy.hpp"
#include "../core/Tools.hpp"
#include "Stage.hpp"

#include <QRandomGenerator>
#include <QStandardPaths>

class UiTest : public QObject {
    Q_OBJECT
    Stage&  s;
    Ground& g;

    void demo() {
        QImage photo(1200, 800, QImage::Format_RGB32);
        QPainter p(&photo);
        QLinearGradient sky(0, 0, 0, 800);
        sky.setColorAt(0, "#dfeaf2");
        sky.setColorAt(1, "#7f9a6b");
        p.fillRect(photo.rect(), sky);
        p.setBrush(QColor("#c9b26a"));
        p.drawEllipse(QPoint(860, 300), 90, 90);
        p.end();
        g.folder("Photos");
        photo.save(g.path("Photos/Meadow.png"));
        photo.scaled(500, 900).save(g.path("Tall.jpg"));
        for (const auto* f : {"Projects/Bridge", "Projects/Tower", "Letters", "Downloads", "Music"})
            g.folder(f);
        g.write("Projects/Bridge/loads.csv", "a,b\n1,2\n");
        g.write("Letters/To the mayor.txt", "Dear mayor,\n\nthe bridge holds.\n");
        g.write("Notes on the arch of the old bridge and its weight.txt", "An arch carries by pressure alone.\n");
        g.write("main.cpp", "#include <cmath>\nint main() { return 0; } // done\n");
        g.write("report.pdf", "%PDF-1.4\n");
        g.write("Song.mp3", QByteArray(5000000, 'x'));
        g.write("Film.mkv", "x");
        g.write("table.ods", "x");
        g.write("backup.zip", "PK\3\4");
        g.write(".hidden", "x");
        Tags::set(g.path("main.cpp"), {"Red", "Blue"});
    }

  public:
    explicit UiTest(Stage& stage) : s(stage), g(stage.ground) {}

  private slots:
    void initTestCase() { demo(); }
    void cleanup() {
        s.stop();
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }

    void views() {
        s.start({g.path()});
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 13);
        QCOMPARE(s.ask("space.pane.list.title").toString(), "t");
        QTest::mouseClick(s.window(), Qt::LeftButton, {}, s.spot("Projects"));
        QCOMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("Projects")});
        QVERIFY(s.picture("icons-light"));
        s.key(Qt::Key_2, Qt::ControlModifier);
        QCOMPARE(s.ask("space.pane.view").toString(), "list");
        s.key(Qt::Key_Right);                                  // unfolds what is chosen
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 15);
        QVERIFY(s.picture("list-light"));
        s.key(Qt::Key_3, Qt::MetaModifier);                    // the other Command
        QCOMPARE(s.ask("space.pane.view").toString(), "columns");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 13);
        QTest::mouseClick(s.window(), Qt::LeftButton, {}, s.spot("Photos"));
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("Photos"));
        s.key(Qt::Key_Right);
        QTRY_COMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("Photos/Meadow.png")});
        QVERIFY(s.picture("columns-light"));
        s.key(Qt::Key_4, Qt::ControlModifier);
        QTRY_VERIFY(s.ask("space.pane.face.entry !== null").toBool());
        QVERIFY(s.picture("gallery-light"));
    }
    void dark() {
        s.start({g.path()}, true);
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 13);
        s.ask("space.run('view:icons')");
        s.ask("space.run('group:kind')");
        s.ask("space.pane.list.pickPaths(['" + g.path("main.cpp") + "', '" + g.path("Tall.jpg") + "'])");
        QVERIFY(s.picture("groups-dark"));
        s.ask("space.run('group:')");
        s.ask("space.pane.list.pickPaths(['" + g.path("main.cpp") + "'])");
        s.key(Qt::Key_I, Qt::ControlModifier);
        QVERIFY(s.picture("info-dark"));
        s.key(Qt::Key_I, Qt::ControlModifier);
        s.key(Qt::Key_Space);
        QVERIFY(s.picture("look-dark"));
        s.key(Qt::Key_Space);
        s.ask("space.run('split')");
        s.ask("space.run('new-tab')");
        s.ask("space.tab = 0");
        QVERIFY(s.picture("split-dark"));
    }
    void renames() {
        s.open(s.set("a", {"one.txt", "two.txt"}), 2);
        s.type("tw");                                          // the first letters choose
        QCOMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("a/two.txt")});
        s.key(Qt::Key_Return);
        s.type("three");                                       // the ending is not selected, so it stays
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"one.txt", "three.txt"}));
        QTRY_COMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("a/three.txt")});
        s.key(Qt::Key_Z, cmd);
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"one.txt", "two.txt"}));
        s.key(Qt::Key_Z, cmd | shift);
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"one.txt", "three.txt"}));
        s.key(Qt::Key_Return);
        s.type("nothing");
        s.key(Qt::Key_Backspace, Qt::MetaModifier);            // not the file: the field has the keys
        s.key(Qt::Key_D, cmd);
        s.key(Qt::Key_Escape);
        s.settled();
        QCOMPARE(s.names("a"), (QStringList{"one.txt", "three.txt"}));
    }
    void takesBackWhatWasTyped() {                             // the Mac's way, in each kind of field
        s.open(s.set("typed", {"x.txt"}), 1);
        s.ask("space.pane.list.pick(0)");
        s.key(Qt::Key_Return);
        s.type("one two");
        s.key(Qt::Key_Backspace, option);
        s.type("six");
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("typed"), QStringList{"one six.txt"});
        s.key(Qt::Key_Return);
        s.type("gone");
        s.key(Qt::Key_Backspace, cmd);
        s.type("new");
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("typed"), QStringList{"new.txt"});
        s.key(Qt::Key_F, cmd);
        s.type("old bridge");
        s.key(Qt::Key_Backspace, option);
        QTRY_COMPARE(s.ask("space.query.text").toString(), "old");
        s.key(Qt::Key_Backspace, cmd);
        QTRY_COMPARE(s.ask("space.query.text || ''").toString(), "");
        s.key(Qt::Key_Escape);
        s.ask("space.run('go-to')");
        QTest::qWait(400);
        const auto typed = [&] { return s.window()->activeFocusItem()->property("text").toString(); };
        s.type("/home/ada");
        s.key(Qt::Key_Backspace, option);
        QCOMPARE(typed().right(5), "home/");
        s.key(Qt::Key_Backspace, cmd);
        QCOMPARE(typed(), "");
        s.key(Qt::Key_Escape);
        s.settled();
        QCOMPARE(s.names("typed"), QStringList{"new.txt"});
    }
    void newFolder() {
        s.open(s.set("b", {"x.txt"}), 1);
        s.key(Qt::Key_N, cmd | shift);
        s.settled();
        QTRY_COMPARE(s.ask("space.pane.board.renaming").toString(), g.path("b/New Folder"));
        s.type("Plans");
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("b"), (QStringList{"Plans", "x.txt"}));
        s.ask("space.pane.list.pickPaths(['" + g.path("b/x.txt") + "'])");
        s.ask("space.run('new-folder-with')");
        s.settled();
        QTRY_COMPARE(s.ask("space.pane.board.renaming").toString(), g.path("b/New Folder with Items"));
        s.key(Qt::Key_Escape);
        QCOMPARE(s.names("b/New Folder with Items"), QStringList{"x.txt"});
    }
    void copies() {
        s.open(s.set("c", {"a.txt", "In/"}), 2);
        s.type("a");
        s.key(Qt::Key_C, cmd);
        s.key(Qt::Key_V, cmd);
        s.settled();
        QCOMPARE(s.names("c"), (QStringList{"In", "a copy.txt", "a.txt"}));
        QTRY_COMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("c/a copy.txt")}); // what is new is chosen
        s.key(Qt::Key_D, cmd);
        s.settled();
        QCOMPARE(s.names("c").size(), 4);
        s.type("a.");
        s.key(Qt::Key_C, cmd);
        s.ask("space.run('go:" + g.path("c/In") + "')");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 0);
        s.key(Qt::Key_V, cmd | option);                        // not a copy: it moves here
        s.settled();
        QCOMPARE(s.names("c/In"), QStringList{"a.txt"});
        QVERIFY(!g.there("c/a.txt"));
        s.key(Qt::Key_BracketLeft, cmd);
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("c"));
        s.key(Qt::Key_BracketRight, cmd);
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("c/In"));
        s.key(Qt::Key_Up, cmd);
        QTRY_COMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("c/In")});
        s.key(Qt::Key_Down, cmd);                              // and in again
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("c/In"));
    }
    void asksWhatToReplace() {
        const auto folder = s.set("d", {"a.txt", "b.txt", "In/a.txt", "In/b.txt"});
        g.write("d/a.txt", "new a");
        g.write("d/b.txt", "new b");
        s.open(folder, 3);
        s.ask("space.pane.list.pickPaths(['" + folder + "/a.txt', '" + folder + "/b.txt'])");
        s.key(Qt::Key_C, cmd);
        s.ask("space.run('go:" + folder + "/In')");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 2);
        s.key(Qt::Key_V, cmd);
        QTRY_VERIFY(s.ask("space.frame.sheets").toBool());
        QVERIFY(s.picture("question"));
        s.key(Qt::Key_Return);                                 // the usual answer: keep both
        QTest::qWait(300);
        s.key(Qt::Key_Escape);                                 // and stop at the second
        s.settled();
        QCOMPARE(s.names("d/In"), (QStringList{"a 2.txt", "a.txt", "b.txt"}));
        QCOMPARE(g.read("d/In/a 2.txt"), "new a");
        QCOMPARE(g.read("d/In/a.txt"), "content of In/a.txt");
        QCOMPARE(g.read("d/In/b.txt"), "content of In/b.txt");
    }
    void throwsAway() {
        s.open(s.set("e", {"old.txt", "keep.txt"}), 2);
        s.type("ol");
        s.key(Qt::Key_Backspace, cmd);
        QTest::qWait(120);
        QVERIFY(s.picture("falling"));
        s.settled();
        QCOMPARE(s.names("e"), QStringList{"keep.txt"});
        s.ask("space.run('go:trash:')");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 1);
        QCOMPARE(s.ask("space.pane.list.get(0).name").toString(), "old.txt");
        s.key(Qt::Key_A, cmd);
        s.ask("space.run('restore')");
        s.settled();
        QCOMPARE(s.names("e"), (QStringList{"keep.txt", "old.txt"}));
        s.ask("space.run('go:" + g.path("e") + "')");
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 2);
        s.type("ol");
        s.key(Qt::Key_Backspace, cmd | option);                // for good: only after a question
        QTest::qWait(200);
        QCOMPARE(s.names("e").size(), 2);
        s.key(Qt::Key_Escape);
        s.settled();
        QCOMPARE(s.names("e").size(), 2);
        s.key(Qt::Key_Backspace, cmd | option);
        QTest::qWait(200);
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("e"), QStringList{"keep.txt"});
        s.ask("space.run('go:trash:')");
        QTest::qWait(200);
        QCOMPARE(s.ask("space.pane.list.count").toInt(), 0);
        QVERIFY(s.picture("trash-empty"));
    }
    void carries() {
        s.open(s.set("f", {"Box/", "a.txt", "b.txt", "c.txt"}), 4);
        const auto from = s.spot("a.txt"), to = s.spot("Box");
        QTest::mousePress(s.window(), Qt::LeftButton, {}, from);
        for (int i = 1; i <= 12; ++i) {
            QTest::mouseMove(s.window(), from + (to - from) * i / 12);
            QTest::qWait(16);
        }
        QVERIFY(s.ask("space.hand.held").toBool());
        QCOMPARE(s.ask("space.hand.over.path").toString(), g.path("f/Box"));
        QVERIFY(s.picture("carried"));                         // it waits long enough here for the folder to open
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("f/Box"));
        QTest::mouseRelease(s.window(), Qt::LeftButton, {}, to);
        s.settled();
        QCOMPARE(s.names("f/Box"), QStringList{"a.txt"});
        QCOMPARE(s.names("f"), (QStringList{"Box", "b.txt", "c.txt"}));
        s.key(Qt::Key_Z, cmd);
        s.settled();
        QCOMPARE(s.names("f").size(), 4);
    }
    void bandAndMenu() {
        s.open(s.set("g", {"1.txt", "2.txt", "3.txt", "4.txt"}), 4);
        const auto a = s.spot("1.txt"), b = s.spot("3.txt");
        QTest::mousePress(s.window(), Qt::LeftButton, {}, a - QPoint(52, 10));
        for (int i = 1; i <= 8; ++i)
            QTest::mouseMove(s.window(), a - QPoint(52, 10) + (b - a + QPoint(52, 30)) * i / 8);
        QVERIFY(s.picture("band"));
        QTest::mouseRelease(s.window(), Qt::LeftButton, {}, b);
        QCOMPARE(s.ask("space.pane.list.picks").toInt(), 3);
        QTest::mouseClick(s.window(), Qt::LeftButton, cmd, s.spot("2.txt")); // out of the three
        QCOMPARE(s.ask("space.pane.list.paths()").toStringList(), (QStringList{g.path("g/1.txt"), g.path("g/3.txt")}));
        QTest::mouseClick(s.window(), Qt::LeftButton, shift, s.spot("4.txt"));
        QVERIFY(s.ask("space.pane.list.isPicked(3)").toBool());
        QTest::mouseClick(s.window(), Qt::RightButton, {}, s.spot("1.txt"));
        QTest::qWait(300);
        QVERIFY(s.ask("space.frame.sheets").toBool());
        QVERIFY(s.picture("menu"));
        s.key(Qt::Key_Escape);
        QTRY_VERIFY(!s.ask("space.frame.sheets").toBool());
        s.key(Qt::Key_A, cmd);                                 // the keys belong to the files again
        QCOMPARE(s.ask("space.pane.list.picks").toInt(), 4);
    }
    void searches() {
        s.open(s.set("h", {"Bridge.txt", "In/bridge of sighs.txt", "In/Tower.txt"}), 2);
        s.key(Qt::Key_F, cmd);
        s.type("bridge");
        s.key(Qt::Key_T, cmd);                                 // keys that leave files alone work from here too
        QCOMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.key(Qt::Key_W, cmd);
        QTRY_VERIFY(s.ask("space.bar.searching").toBool());
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 2);
        QVERIFY(s.picture("search"));
        s.ask("space.search({ inside: true, text: 'Tower' })"); // written in it
        QTRY_COMPARE(s.ask("space.pane.list.count").toInt(), 1);
        QCOMPARE(s.ask("space.pane.list.get(0).name").toString(), "Tower.txt");
        s.key(Qt::Key_Escape);
        QTRY_COMPARE(s.ask("space.pane.location").toString(), g.path("h"));
        s.type("br");
        QCOMPARE(s.ask("space.pane.list.paths()").toStringList(), QStringList{g.path("h/Bridge.txt")});
    }
    void manyNames() {
        s.open(s.set("i", {"IMG_1.jpg", "IMG_2.jpg", "IMG_10.jpg"}), 3);
        s.key(Qt::Key_A, cmd);
        s.key(Qt::Key_Return);
        QTest::qWait(300);
        s.type("IMG_");
        s.key(Qt::Key_Tab);
        s.type("Bridge ");
        QVERIFY(s.picture("rename-many"));
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("i"), (QStringList{"Bridge 1.jpg", "Bridge 10.jpg", "Bridge 2.jpg"}));
        s.key(Qt::Key_Z, cmd);
        s.settled();
        QCOMPARE(s.names("i"), (QStringList{"IMG_1.jpg", "IMG_10.jpg", "IMG_2.jpg"}));
        s.key(Qt::Key_A, cmd);
        s.key(Qt::Key_Return);
        QTest::qWait(300);
        QTest::mouseClick(s.window(), Qt::LeftButton, {}, s.word("Add Text"));
        s.key(Qt::Key_Escape);
        QTest::qWait(500);
        s.key(Qt::Key_Return);                                 // the next time it opens as it was left, and what is typed arrives
        QTest::qWait(300);
        s.type("x");
        s.key(Qt::Key_Return);
        s.settled();
        QCOMPARE(s.names("i"), (QStringList{"IMG_10x.jpg", "IMG_1x.jpg", "IMG_2x.jpg"}));
    }
    void convertsOnlyWhatItCan() {
        s.set("j", {"note.txt"});
        QImage(40, 40, QImage::Format_RGB32).save(g.path("j/red.png"));
        s.open(g.path("j"), 2);
        s.type("re");
        s.ask("space.run('convert')");
        QVERIFY(s.picture("convert"));
        s.key(Qt::Key_Escape);
        QTRY_VERIFY(!s.ask("space.frame.sheets").toBool());
        QCOMPARE(s.names("j").size(), 2);
    }
    void makesSmaller() {
        if (!Tools::missing({"magick"}).isEmpty())
            QSKIP("magick is not here");
        s.set("m", {"note.txt"});
        QImage noise(900, 700, QImage::Format_RGB32);
        for (int y = 0; y < noise.height(); ++y)
            for (int x = 0; x < noise.width(); ++x)
                noise.setPixel(x, y, QRandomGenerator::global()->generate());
        noise.save(g.path("m/Garden.png"));                    // nearly two megabytes
        s.open(g.path("m"), 2);
        s.type("ga");
        s.ask("space.run('convert')");
        s.ask("space.conversion.group = 'Smaller'");
        s.ask("space.conversion.to = 'fit:1000000'");
        QCOMPARE(s.ask("space.conversion.above").toInt(), 1);
        QVERIFY(s.picture("convert-smaller"));
        s.key(Qt::Key_Return);
        s.settled();
        QTRY_VERIFY(s.names("m").contains("Garden smaller.jpg"));
        QVERIFY(QFileInfo(g.path("m/Garden smaller.jpg")).size() <= 1'000'000);
    }
    void tidiesDownloads() {
        Tidy::settles = 0;                                     // the files of a test are all brand new
        const auto downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
        QVERIFY(downloads.startsWith(g.path()) || downloads.startsWith(QDir::tempPath()));
        QDir().mkpath(downloads);
        for (const auto* name : {"invoice.pdf", "letter.docx", "beach.jpg", "harbor.png", "song.mp3", "sources.zip", "editor.pkg.tar.zst", "half.iso.part"}) {
            QFile f(downloads + '/' + name);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write(QByteArray(40000, 'x')) > 0);
        }
        s.start(QStringList{downloads});
        QTRY_COMPARE(s.ask("space.pane.location").toString(), downloads);
        s.ask("space.run('tidy')");
        QTRY_VERIFY(s.ask("space.frame.sheets").toBool());
        QVERIFY(s.picture("tidy"));
        s.key(Qt::Key_Return);
        s.settled();
        QTRY_VERIFY(QFile::exists(downloads + "/Pictures/beach.jpg"));
        QVERIFY(QFile::exists(downloads + "/half.iso.part"));
        s.ask("space.run('tidy')");
        QVERIFY(s.picture("tidy-again"));
        s.key(Qt::Key_Escape);
        s.ask("space.run('undo')");
        s.settled();
        QTRY_VERIFY(QFile::exists(downloads + "/beach.jpg") && !QFile::exists(downloads + "/Pictures"));
    }
    void tabsAndWindows() {
        const auto folder = s.set("k", {"A/", "B/"});
        s.open(folder, 2);
        s.key(Qt::Key_T, cmd);
        QCOMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.run('go:" + folder + "/A')");
        QCOMPARE(s.ask("space.tab").toInt(), 1);
        s.key(Qt::Key_BraceLeft, cmd | shift);
        QCOMPARE(s.ask("space.pane.location").toString(), folder);
        s.key(Qt::Key_W, cmd);
        QCOMPARE(s.ask("space.tabs.count").toInt(), 1);
        QCOMPARE(s.ask("space.pane.location").toString(), folder + "/A");
        s.key(Qt::Key_N, cmd);
        QCOMPARE(s.windows().size(), 2);
        s.windows().last()->close();
        QTRY_COMPARE(s.windows().size(), 1);
        // Another app wants to show a file, as over D-Bus.
        g.write("k/B/this.txt");
        emit s.vault().wanted(folder + "/B", {folder + "/B/this.txt"});
        QCOMPARE(s.windows().size(), 2);
        QTRY_COMPARE(s.ask("space.pane.list.paths()", s.windows().last()).toStringList(), QStringList{folder + "/B/this.txt"});
    }
    void withCommandApart() {                                  // ⌘ and two clicks: a tab of its own, or a window
        const auto folder = s.set("apart", {"One/", "a.txt"});
        s.open(folder, 2);
        QTest::mouseDClick(s.window(), Qt::LeftButton, cmd, s.spot("One"));
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        QCOMPARE(s.ask("space.pane.location").toString(), folder + "/One");
        s.ask("space.closeTab(1)");
        QCOMPARE(s.ask("space.pane.location").toString(), folder);
        s.click(s.word("Home"), Qt::LeftButton, cmd);           // in the sidebar one click does it
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.closeTab(1)");
        s.ask("space.prefer({ inTabs: false })");
        QTest::mouseDClick(s.window(), Qt::LeftButton, cmd, s.spot("One"));
        QTRY_COMPARE(s.windows().size(), 2);
        s.ask("space.prefer({ inTabs: true })");
        s.windows().last()->close();
        QTRY_COMPARE(s.windows().size(), 1);
    }
    void settings() {
        s.set("p", {"One/", "Two/", "One/a.txt"});
        const auto folder = g.path("p");
        s.open(folder, 2);
        s.key(Qt::Key_Comma, cmd);
        const auto other = [&] { return qobject_cast<QQuickWindow*>(s.ask("app.choices").value<QObject*>()); };
        auto* const w = other();
        QVERIFY(w);
        s.key(Qt::Key_Comma, cmd);
        QCOMPARE(other(), w);                                  // one is enough
        const auto press = [&](const QString& text) {
            const auto at = s.word(text, w->contentItem());
            QVERIFY2(at.x() >= 0, qPrintable("nowhere: " + text));
            QTest::mouseClick(w, Qt::LeftButton, {}, at);
            QTest::qWait(80);
        };
        press("Home");
        QTest::qWait(400);                                     // the menu has come to rest
        press("Documents");
        QCOMPARE(s.ask("space.prefs.start").toString(), "Documents");
        press("Open folders in tabs instead of new windows");
        QVERIFY(!s.ask("space.prefs.inTabs").toBool());
        press("Open folders in tabs instead of new windows");
        press("Tags");
        press("Red");
        QVERIFY(!s.ask("space.sidebarItem.shown.some(p => p.rows.some(r => r.location === 'tag:Red'))").toBool());
        QVERIFY(s.ask("space.sidebarItem.shown.some(p => p.rows.some(r => r.location === 'tag:Blue'))").toBool());
        press("Red");
        press("Sidebar");
        press("Computer");
        QVERIFY(!s.ask("space.sidebarItem.shown.some(p => p.rows.some(r => r.id === '/'))").toBool());
        press("Computer");
        QCOMPARE(s.ask("JSON.stringify(space.sidebarItem.shown) === JSON.stringify(vault.places.sections)").toBool(), true);
        press("Advanced");
        press("Every folder keeps its own view");
        press("Search the Current Folder");
        QTest::qWait(400);
        press("Search This Computer");
        QVERIFY(s.ask("space.prefs.everywhere && space.prefs.ownViews").toBool());
        QTest::keyClick(w, Qt::Key_Escape);
        QTRY_VERIFY(!other());
        s.window()->requestActivate();                         // here no desktop does it
        QTRY_VERIFY(s.window()->isActive());
        s.ask("space.run('view:list')");                       // this folder only
        s.ask("space.run('go:" + folder + "/One')");
        QCOMPARE(s.ask("space.pane.view").toString(), "icons");
        s.ask("space.run('hidden')");                          // this one everywhere
        s.key(Qt::Key_Up, cmd);
        QCOMPARE(s.ask("space.pane.location").toString(), folder);
        QCOMPARE(s.ask("space.pane.view").toString(), "list");
        QVERIFY(s.ask("space.pane.options.hidden").toBool());
        s.ask("space.run('hidden')");
        s.key(Qt::Key_N, cmd);
        auto* second = s.windows().last();
        QCOMPARE(s.ask("space.pane.location", second).toString(), QDir::homePath() + "/Documents");
        s.ask("space.prefer({ ownViews: false, start: '', everywhere: false })", second); // and the first one hears of it
        QCOMPARE(s.ask("space.prefs.ownViews").toBool(), false);
        second->close();
        QTRY_COMPARE(s.windows().size(), 1);
        s.ask("space.run('view:icons')");
    }
    void anySize() {
        s.open(g.path(), int(QDir(g.path()).entryList(QDir::AllEntries | QDir::NoDotAndDotDot).size()));
        for (const auto wide : {268, 400, 700, 2560})
            for (const auto* view : {"icons", "list", "columns", "gallery"}) {
                s.window()->resize(wide, 620);
                s.ask(QStringLiteral("space.run('view:%1')").arg(view));
                QTest::qWait(60);
                if (wide != 2560 || view == QByteArray("icons"))
                    QVERIFY(s.picture(QStringLiteral("size-%1-%2").arg(wide).arg(view)));
            }
        s.ask("space.showKeys()");
        QVERIFY(s.picture("keys"));
    }
};

int main(int argc, char** argv) { return onStage<UiTest>(argc, argv); }
#include "ui_test.moc"
