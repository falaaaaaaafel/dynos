// The window: what menus, keys and the mouse do with real documents.
#include "../../common/tests/Again.hpp"
#include "Stage.hpp"

#include <QClipboard>

class WindowTest : public QObject {
    Q_OBJECT
    Stage&  s;
    QString pdf, red, blue;

    QVariant inside(const QString& what) {                     // asked where Menus.js and Deeds.js are known
        auto*          part = s.ask("space").value<QQuickItem*>()->childItems().first();
        QQmlExpression e(qmlContext(part), part, what);
        const auto     v = e.evaluate();
        if (e.hasError()) s.warnings << e.error().toString();
        return v;
    }

  public:
    explicit WindowTest(Stage& stage) : s(stage) {}

  private slots:
    void initTestCase() {
        pdf = s.put("paper.pdf", Paper::usual());
        QImage i(320, 200, QImage::Format_RGB32);
        for (int y = 0; y < i.height(); ++y)
            for (int x = 0; x < i.width(); ++x) i.setPixelColor(x, y, QColor(x * 255 / 320, 60, y * 255 / 200));
        red  = s.put("one.png", encoded(i, "png"));
        blue = s.put("two.png", encoded(plain(100, 300, Qt::blue), "png"));
    }
    void cleanup() {
        s.stop();
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }

    void init() { QFile::remove(home().path() + "/data/places.json"); }

    void everyEntryDoesSomething() {
        s.open({pdf});
        const auto wrong = inside(R"JS((() => {
            const wrong = [], keys = {}, w = Object.assign({}, space.now, { recents: [{ path: "/a", name: "a" }], tabs: 2, moving: true, bookmarks: [{ index: 0, name: "x" }], chosen: 2, picks: 2, area: true, text: true, kind: "length", wordy: true })
            const walk = (items, bar) => { for (const i of items) {
                if (i.items) walk(i.items, bar)
                if (i.line || i.heading || i.items || !i.id) continue
                if (!Deeds.ACTS[i.id.indexOf(":") < 0 ? i.id : i.id.slice(0, i.id.indexOf(":"))]) wrong.push("nobody does " + i.id)
                if (/ctrl/i.test(i.label + i.key)) wrong.push("Ctrl in " + i.label)
                for (const k of bar ? [i.key, i.also] : []) if (k) { if (keys[k] && keys[k] !== i.id) wrong.push(k + " twice: " + i.id + ", " + keys[k]); keys[k] = i.id }
            } }
            const kinds = [w, Object.assign({}, w, { pdf: false, picture: true }), Object.assign({}, w, { chosen: 0 }), Object.assign({}, w, { chosen: 0, text: false }), Object.assign({}, w, { chosen: 0, text: false, area: false })]
            for (const k of kinds.slice(0, 2)) { for (const i in keys) delete keys[i]; for (const m of Menus.all(k)) walk(m.items, true) }
            const says = (items, bar) => items.forEach(i => { if (i.items) says(i.items, bar); if (i.key && i.key !== "↩") { const real = Menus.find(bar, i.key); if (!real || real.id !== i.id) wrong.push(i.label + " is not on " + i.key) } })
            for (const k of kinds) for (const items of [Menus.here(k, "move"), Menus.here(k, ""), Menus.here(k, "", { url: "x" }), Menus.page(k), Menus.more(k), Menus.views(k)]) { walk(items); says(items, Menus.all(k)) }
            return wrong.join("\n")
        })())JS").toString();
        QCOMPARE(wrong, QString());
    }
    // A shortcut that the desktop keeps for itself never arrives here. Its list is what Help shows (menus/Shortcuts.js).
    void nothingOfTheDesktop() {
        QFile list(QStringLiteral(DYNOS_SHELL "/menus/Shortcuts.js"));
        QVERIFY(list.open(QIODevice::ReadOnly));
        QHash<QString, QString> taken;
        static const QRegularExpression row(QStringLiteral("\\[\"([^\"]+)\", \"([^\"]+)\", \"(SUPER[^\"]*)\"\\]"));
        for (auto it = row.globalMatch(QString::fromUtf8(list.readAll())); it.hasNext();) { const auto m = it.next(); taken[m.captured(2)] = m.captured(1); }
        QCOMPARE(taken.value("⌥⌘C"), QString("Center"));
        s.open({pdf});
        const auto  ours = inside(R"JS((() => { const all = [], walk = items => { for (const i of items) { if (i.items) walk(i.items); for (const k of [i.key, i.also]) if (k) all.push(k + " " + i.label) } }; for (const m of Menus.all(space.now)) walk(m.items); return all.join("\n") })())JS").toString().split('\n');
        QStringList both;
        QVERIFY(ours.size() > 40);
        for (const auto& o : ours) { const auto key = o.section(' ', 0, 0); if (taken.contains(key) && key != "⌃⌘F" && taken[key] != o.section(' ', 1)) both << o + " is " + taken[key]; }
        QCOMPARE(both.join(", "), QString());
    }
    void startsEmpty() {
        s.start({});
        QCOMPARE(s.ask("space.tabs.count").toInt(), 0);
        QVERIFY(s.picture("window-empty"));
    }
    void missingAndBroken() {
        const auto bad = s.put("bad.pdf", "%PDF-1.7 nothing");
        s.start({bad});
        QTRY_VERIFY(s.sheet());
        QTRY_VERIFY(s.word("bad.pdf").x() > 0);
        s.click("OK");
        QTRY_VERIFY(!s.sheet());
        s.ask("space.open(['" + s.path("nowhere.png") + "'])");
        QTRY_VERIFY(s.sheet());
        s.key(Qt::Key_Escape);
        QTRY_VERIFY(!s.sheet());
    }
    void looksAround() {
        s.open({pdf});
        QCOMPARE(s.folio()->count(), 3);
        QCOMPARE(s.window()->title(), QString("paper.pdf – Prism"));
        QCOMPARE(s.ask("space.stage.fit").toString(), QString("width"));
        NEAR(s.ask("space.stage.zoom * 595").toDouble(), s.ask("space.stage.width - 40").toDouble(), 1);
        s.key(Qt::Key_Down, cmd);
        QTRY_COMPARE(s.folio()->current(), 1);
        QTest::qWait(900);
        QCOMPARE(s.folio()->current(), 1);                     // the pages that passed by did not take its place
        s.key(Qt::Key_End);
        QTRY_COMPARE(s.folio()->current(), 2);
        s.key(Qt::Key_BracketLeft, cmd);                       // back is for jumps; these were steps
        s.key(Qt::Key_2, cmd);
        QVERIFY(!s.ask("space.stage.flowing").toBool());
        s.key(Qt::Key_3, cmd);
        QVERIFY(s.ask("space.stage.two").toBool());
        QVERIFY(s.picture("window-two"));
        s.key(Qt::Key_1, cmd);
        s.key(Qt::Key_0, cmd);
        s.settle();
        QCOMPARE(s.ask("space.stage.percent").toInt(), 100);
        const double was = s.ask("space.stage.zoom").toDouble();
        s.key(Qt::Key_Equal, cmd);
        QTRY_COMPARE(s.ask("space.stage.zoom").toDouble() / was, M_SQRT2);
        s.key(Qt::Key_9, cmd);
        QTRY_COMPARE(s.ask("space.stage.fit").toString(), QString("fit"));
        // Zooming keeps what is under the pointer where it is.
        QTest::qWait(400);
        s.ask("space.jump(0)");
        QTest::qWait(700);
        s.key(Qt::Key_0, cmd);
        QTest::qWait(500);
        const auto before = s.ask("(() => { const u = space.stage.unitAt(420, 300, false); return Qt.point(u.x, u.y) })()").toPointF();
        s.ask("space.stage.setZoom(space.stage.zoom * 2.3, 420, 300)");
        const auto after = s.ask("(() => { const u = space.stage.unitAt(420, 300, false); return Qt.point(u.x, u.y) })()").toPointF();
        NEAR(before.x(), after.x(), 0.6);
        NEAR(before.y(), after.y(), 0.6);
    }
    void throwsThePage() {
        s.open({pdf});
        s.ask("space.stage.setZoom(3); space.stage.fit = ''");
        const auto y = [&] { return s.ask("space.stage.glide.y").toDouble(); };
        const double was = y();
        s.run("tool:hand");
        const QPoint from(600, 500), to(600, 320);
        s.pull(from, to, {}, 6);
        const double let = y();
        QVERIFY(let > was + 120);
        QTest::qWait(500);
        QVERIFY2(y() > let + 20, "it slides on");
        s.ask("space.stage.glide.put(0, 0)");
        s.pull(QPoint(600, 200), QPoint(600, 600), {}, 20);
        QTRY_VERIFY(!s.ask("space.stage.glide.moving").toBool());
        NEAR(y(), 0, 0.01);                                    // over the edge, and back
    }
    void searches() {
        s.open({pdf});
        s.key(Qt::Key_F, cmd);
        s.type("krypton");
        QTRY_COMPARE(s.folio()->finder()->count(), 1);
        QCOMPARE(s.ask("space.side").toString(), QString("found"));
        QVERIFY(s.word("1 result").x() > 0);
        QVERIFY(s.picture("window-found"));
        s.ask("space.prefer({ case: true }); space.search('krypton')");
        QTRY_COMPARE(s.folio()->finder()->count(), 0);
        s.ask("space.prefer({ case: false })");
        s.key(Qt::Key_Escape);
        QTRY_VERIFY(!s.ask("space.searching").toBool());
        QCOMPARE(s.folio()->finder()->text(), QString());
    }
    void choosesWordsAndFollowsLinks() {
        s.open({pdf});
        s.pull(s.spot(0, 73, 196), s.spot(0, 260, 196));
        QVERIFY(s.ask("space.bench.hasText").toBool());
        s.key(Qt::Key_C, cmd);
        QVERIFY2(QGuiApplication::clipboard()->text().contains("KRYPTON"), qPrintable(QGuiApplication::clipboard()->text()));
        s.key(Qt::Key_Escape);
        QVERIFY(!s.ask("space.bench.hasText").toBool());
        s.click(s.spot(0, 100, 842 - 740));                    // the link inside the document
        QTRY_COMPARE(s.folio()->current(), 1);
        s.key(Qt::Key_BracketLeft, cmd);
        QTRY_COMPARE(s.folio()->current(), 0);
        QTest::qWait(900);
        s.click(s.spot(0, 100, 842 - 770));                    // one that leads out is asked about
        QTRY_VERIFY(s.sheet());
        QVERIFY(s.word("https://example.org/a").x() > 0);
        s.key(Qt::Key_Escape);
    }
    void marksUp() {
        s.open({pdf});
        s.key(Qt::Key_A, cmd | shift);
        QVERIFY(s.ask("space.marking").toBool());
        QTest::qWait(100);
        s.click("Shapes");
        s.click("Rectangle");
        QCOMPARE(s.ask("space.bench.tool").toString(), QString("rect"));
        s.pull(s.spot(0, 100, 300), s.spot(0, 300, 380));
        QCOMPARE(s.folio()->marksOf(s.folio()->currentLeaf()).size(), 1);
        QVERIFY(s.folio()->dirty());
        s.ask("space.bench.tool = ''");
        s.click(s.spot(0, 100, 340));
        QCOMPARE(s.ask("space.bench.chosen").toInt(), 1);
        QVERIFY(s.picture("window-marks"));
        s.click("Border Color");
        QTest::qWait(300);
        QVERIFY(s.picture("window-colours"));
        s.key(Qt::Key_Escape);
        QTest::qWait(300);
        s.key(Qt::Key_D, cmd);
        QCOMPARE(s.folio()->marksOf(s.folio()->currentLeaf()).size(), 2);
        s.key(Qt::Key_Backspace);
        QCOMPARE(s.folio()->marksOf(s.folio()->currentLeaf()).size(), 1);
        s.key(Qt::Key_Z, cmd);
        QCOMPARE(s.folio()->marksOf(s.folio()->currentLeaf()).size(), 2);
        // Words are written where they will stand.
        s.run("tool:text");
        s.click(s.spot(0, 120, 262));
        s.type("Hello there");
        QCOMPARE(s.ask("space.bench.editing.text").toString(), QString("Hello there"));
        s.key(Qt::Key_Escape);
        const auto marks = s.folio()->marksOf(s.folio()->currentLeaf());
        QCOMPARE(marks.size(), 3);
        QCOMPARE(marks.last().toMap()["text"].toString(), QString("Hello there"));
        s.ask("space.side = 'notes'");
        QTest::qWait(100);
        QVERIFY(s.word("Hello there").x() > 0);
    }
    void fillsAForm() {
        s.open({s.put("form.pdf", Paper::usual())});
        s.ask("space.jump(2)");
        QTest::qWait(900);
        s.click(s.spot(2, 180, 842 - 710));
        s.settle();
        s.type("Marie");
        s.key(Qt::Key_Tab);
        QTRY_COMPARE(s.folio()->fields(s.folio()->leafAt(2))[0].toMap()["value"].toString(), QString("Marie"));
        // Saved while one still writes: what stands in the field goes along.
        s.click(s.spot(2, 180, 842 - 710));
        s.key(Qt::Key_A, cmd);
        s.type("Curie");
        s.key(Qt::Key_S, cmd);
        QTRY_COMPARE(s.folio()->fields(s.folio()->leafAt(2))[0].toMap()["value"].toString(), QString("Curie"));
        QTRY_VERIFY(!s.folio()->dirty());
        s.still();
        s.click(s.spot(2, 106, 842 - 666));
        QTRY_COMPARE(s.folio()->fields(s.folio()->leafAt(2))[1].toMap()["value"].toBool(), true);
        s.click(s.spot(2, 150, 842 - 630));
        QTRY_VERIFY(s.word("Venus").x() > 0);
        s.click("Venus");
        const auto star = s.folio()->fields(s.folio()->leafAt(2))[2].toMap();
        QCOMPARE(star["choices"].toList().value(star["value"].toList().value(0).toInt()).toString(), QString("Venus"));
        QVERIFY(s.picture("window-form"));
    }
    void savesAndRemembersThePlace() {
        const auto mine = s.put("mine.pdf", Paper::usual());
        s.open({mine});
        s.ask("space.jump(1)");
        QTest::qWait(900);
        s.key(Qt::Key_B, cmd);
        QCOMPARE(s.ask("space.now.bookmarks.length").toInt(), 1);
        s.key(Qt::Key_R, cmd);
        QVERIFY(s.folio()->dirty());
        s.key(Qt::Key_S, cmd);
        s.still();
        QTRY_VERIFY(!s.folio()->dirty());
        s.open({mine});
        QTRY_COMPARE(s.folio()->current(), 1);
        QCOMPARE(s.ask("space.now.bookmarks.length").toInt(), 1);
        QCOMPARE(s.folio()->leafFacts(s.folio()->leafAt(1))["turn"].toInt() % 4, 0); // it is in the file, not beside it
    }
    void asksBeforeClosing() {
        const auto mine = s.put("close.pdf", Paper::usual());
        s.open({mine, red});
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.tab = 0");
        s.ask("space.folio.kind === 'pdf' || (space.tab = 1)");
        s.run("rotate:1");
        QVERIFY(s.folio()->dirty());
        QVERIFY(s.picture("window-tabs"));
        s.key(Qt::Key_W, cmd);
        QTRY_VERIFY(s.sheet());
        QTest::qWait(250);
        QVERIFY(s.picture("window-ask"));
        s.click("Cancel");
        QTRY_VERIFY(!s.sheet());
        QCOMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.leave()");
        QTRY_VERIFY(s.sheet());
        QTest::qWait(300);
        QSignalSpy quit(qApp, &QCoreApplication::aboutToQuit);
        s.click("Save");
        QTRY_COMPARE_WITH_TIMEOUT(s.windows().size(), 0, 5000);
        QImage dummy;
        Q_UNUSED(dummy)
        const auto again = Folio::load(mine, {}, nullptr);
        QCOMPARE(again.leaves[0].size.width(), 842.);          // turned, and saved before the window went
    }
    void asksForEveryPicture() {                               // several in one window that cannot be saved where they are
        const auto one = s.put("one.ico", encoded(plain(32, 32, Qt::red), "ICO")), two = s.put("two.ico", encoded(plain(48, 48, Qt::blue), "ICO"));
        s.open({one, two});
        QCOMPARE(s.folio()->count(), 2);
        s.folio()->turn({s.folio()->leafAt(1)}, 1);
        s.folio()->turn({s.folio()->leafAt(0)}, 1);
        s.folio()->setCurrent(0);
        QVERIFY(!s.folio()->canSave());
        int asked = 0;
        s.prism().chooser()->pretend = [&](const QString&, const QString&) { return QStringList{QUrl::fromLocalFile(s.path("kept %1.png").arg(++asked)).toString()}; };
        s.ask("space.leave()");
        for (int i = 1; i <= 2; ++i) {
            QTRY_VERIFY(s.sheet());
            QTest::qWait(300);
            s.click("Save");
            QTRY_COMPARE(asked, i);
            QTRY_VERIFY(QFile::exists(s.path("kept %1.png").arg(i)));
        }
        QTRY_COMPARE_WITH_TIMEOUT(s.windows().size(), 0, 5000);
        QCOMPARE(QImage(s.path("kept 1.png")).size(), QSize(32, 32));
        QCOMPARE(QImage(s.path("kept 2.png")).size(), QSize(48, 48));
    }
    void closesWhatIsCompared() {                              // a comparison cannot outlive one of its two
        s.open({pdf, red});
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.tab = 0");
        s.ask("space.folio.kind !== 'pdf' || (space.tab = 1)");
        s.run("compare");
        QTRY_VERIFY(inside("pair.item !== null").toBool());
        s.key(Qt::Key_W, cmd);
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 1);
        QTest::qWait(200);
        QVERIFY(inside("pair.item === null").toBool());
    }
    void opensAScreenshotWithItsTools() {                      // the desktop asks for them (DYNOS_MARKUP in main.cpp)
        const auto shot = s.put("shot.png", encoded(plain(400, 300, QColor("#996633")), "png"));
        s.start({shot}, false, false, true);
        QTRY_VERIFY(s.ask("space.folio !== null").toBool());
        QVERIFY(s.ask("space.marking").toBool());
        QTest::qWait(100);
        s.click("Shapes");
        s.click("Rectangle");
        QCOMPARE(s.ask("space.bench.tool").toString(), QString("rect"));
    }
    void editsAPicture() {
        const auto mine = s.put("edit.png", encoded(plain(400, 300, QColor("#336699")), "png"));
        s.open({mine});
        s.key(Qt::Key_K, cmd);
        QVERIFY(s.ask("space.cropping").toBool());
        QTest::qWait(200);
        s.pull(s.spot(0, 0, 0), s.spot(0, 100, 50));
        QVERIFY(s.picture("window-crop"));
        s.key(Qt::Key_Return);
        QTRY_VERIFY(!s.ask("space.cropping").toBool());
        NEAR(s.folio()->sizes()[0].toDouble(), 300, 3);
        NEAR(s.folio()->sizes()[1].toDouble(), 250, 3);
        s.key(Qt::Key_Z, cmd);
        QCOMPARE(s.folio()->sizes()[0].toDouble(), 400.);
        s.key(Qt::Key_I, cmd | option);
        QTRY_VERIFY(s.sheet());
        QTest::qWait(300);
        QVERIFY(s.picture("window-resize"));
        s.ask("space.frame && 0");
        const auto width = s.seek([](QQuickItem* i) { return i->property("label").toString() == "Width" && i->property("input").isValid(); });
        QVERIFY(width);
        s.click(width->mapToScene({200, 14}).toPoint());
        s.key(Qt::Key_A, cmd);
        s.type("200");
        s.key(Qt::Key_Return);
        QTRY_COMPARE(s.folio()->sizes()[0].toDouble(), 200.);
        QCOMPARE(s.folio()->sizes()[1].toDouble(), 150.);
        s.key(Qt::Key_C, cmd | Qt::ShiftModifier);
        QTest::qWait(200);
        QCOMPARE(s.ask("space.panel").toString(), QString("light"));
        QVERIFY(s.picture("window-light"));
        s.click("Auto Levels");
        QTest::qWait(100);
        s.key(Qt::Key_S, cmd);
        s.still();
        QTRY_VERIFY(!s.folio()->dirty());
        QCOMPARE(QImage(mine).size(), QSize(200, 150));
        QVERIFY(s.folio()->hasOriginal());
        s.run("revert");
        QTRY_VERIFY(s.sheet());
        QTest::qWait(250);
        s.click("Revert");
        QTRY_COMPARE(s.folio()->sizes()[0].toDouble(), 400.);
        s.ask("space.panel = ''");
    }
    void choosesAPart() {
        s.open({red});
        s.run("tool:area-rect");
        s.pull(s.spot(0, 40, 40), s.spot(0, 200, 120));
        QVERIFY(s.ask("space.bench.area.leaf !== undefined").toBool());
        QVERIFY(s.picture("window-area"));
        s.run("copy");
        QTRY_COMPARE(QGuiApplication::clipboard()->image().size(), QSize(160, 80));
        s.run("crop-area");
        QCOMPARE(s.folio()->sizes()[0].toDouble(), 160.);
        s.key(Qt::Key_N, cmd);
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        QCOMPARE(s.folio()->sizes()[1].toDouble(), 80.);
    }
    void contactSheet() {
        s.open({pdf});
        s.key(Qt::Key_6, cmd | option);
        QVERIFY(s.ask("space.table").toBool());
        QTest::qWait(300);
        QVERIFY(s.picture("window-sheet"));
        s.key(Qt::Key_Right);
        QCOMPARE(s.folio()->current(), 1);
        s.key(Qt::Key_Right, shift);
        QCOMPARE(s.ask("space.picks.length").toInt(), 2);
        s.key(Qt::Key_Backspace);
        QCOMPARE(s.folio()->count(), 1);
        s.key(Qt::Key_Z, cmd);
        QCOMPARE(s.folio()->count(), 3);
        s.key(Qt::Key_Return);
        QTRY_VERIFY(!s.ask("space.table").toBool());
    }
    // Names and choices of one line that are cut, or would be where the letters are a twentieth wider: every computer has its own.
    static QStringList narrow(QObject* top) {
        QStringList all;
        const std::function<void(QQuickItem*)> look = [&](QQuickItem* i) {
            if (!i || !i->isVisible()) return;
            if (i->inherits("QQuickText") && i->property("elide").toInt() == Qt::ElideRight && i->property("wrapMode").toInt() == 0) {
                const auto* in   = i->parentItem();
                const auto  room = in && in->property("modelData").isValid() ? in->width() - 8 : i->width();
                if (i->implicitWidth() * 1.05 > room) all << QStringLiteral("%1 (%2 of %3)").arg(i->property("text").toString()).arg(i->implicitWidth()).arg(room);
            }
            for (auto* c : i->childItems()) look(c);
        };
        look(qobject_cast<QQuickItem*>(top));
        return all;
    }
    void everySheetOpens() {
        s.open({pdf});
        for (const auto* name : {"export", "prints", "lock", "split", "print", "sign", "details", "settings", "keys"}) {
            s.ask(QStringLiteral("space.sheet('%1')").arg(name));
            QTRY_VERIFY2(s.sheet(), name);
            QTest::qWait(700);
            auto* const shown = s.seek([](QQuickItem* i) { return QByteArray(i->metaObject()->className()).contains("Sheet_QMLTYPE"); });
            QVERIFY2(shown, name);
            const auto tight = narrow(shown);
            QVERIFY2(tight.isEmpty(), qPrintable(QStringLiteral("%1: no room for %2").arg(name, tight.join(", "))));
            QVERIFY(s.picture(QStringLiteral("sheet-") + name));
            s.key(Qt::Key_Escape);
            QTRY_VERIFY2(!s.sheet(), name);
        }
        s.ask("space.sheet('export', { format: 'pdf', squeeze: true })");
        QTest::qWait(900);
        QSignalSpy told(s.folio(), &Folio::estimated);
        QTest::qWait(900);
        QCOMPARE(told.size(), 0);
        QVERIFY(s.picture("sheet-squeeze"));
        s.key(Qt::Key_Escape);
        QTest::qWait(200);
    }
    void exportsAndSplits() {
        s.open({pdf});
        const auto to = s.path("out");
        QDir().mkpath(to);
        QStringList asked;
        s.prism().chooser()->pretend = [&](const QString& mode, const QString& path) { asked << mode + ' ' + path; return QStringList{QUrl::fromLocalFile(mode == "folder" ? to : to + "/paper.png").toString()}; };
        s.ask("space.sheet('export', { format: 'png' })");
        QTest::qWait(500);
        s.click("Current");
        s.click("Export…");
        s.still();
        QTRY_VERIFY(QFile::exists(to + "/paper.png"));
        QCOMPARE(asked.size(), 1);
        QTRY_VERIFY(s.word("Show in Vault").x() > 0);
        s.run("split");
        QTest::qWait(300);
        s.click("Split…");
        s.still();
        QTRY_COMPARE(QDir(to).entryList({"*.pdf"}).size(), 3);
        QCOMPARE(Folio::load(to + "/paper 2.pdf", {}, nullptr).leaves.size(), 1);
    }
    void laysPagesOnPaper() {
        QSizeF     paper(595, 842);
        const auto one = Printing::lay({{842, 595}, {842, 595}}, paper, 18, 1, "fit", "auto");
        QCOMPARE(paper, QSizeF(842, 595));                     // it turns with the page
        QCOMPARE(one.size(), 2);
        QVERIFY(QRectF({0, 0}, paper).contains(one[0][0].cell));
        QVERIFY(std::abs(one[0][0].cell.width() / one[0][0].cell.height() - 842. / 595) < 1e-6);
        paper = {595, 842};
        const auto real = Printing::lay({{200, 100}}, paper, 18, 1, "actual", "upright");
        QCOMPARE(real[0][0].cell, QRectF(197.5, 371, 200, 100));
        for (const int per : {2, 4, 6, 9, 16}) {               // none over another, all inside the margins
            paper = {595, 842};
            const auto many = Printing::lay(QList<QSizeF>(20, {595, 842}), paper, 18, per, "fit", "auto");
            QCOMPARE(many.size(), (20 + per - 1) / per);
            for (const auto& a : many[0]) {
                QVERIFY(QRectF({0, 0}, paper).adjusted(17.99, 17.99, -17.99, -17.99).contains(a.cell));
                for (const auto& b : many[0]) QVERIFY(a.page == b.page || !a.cell.intersects(b.cell));
            }
        }
    }
    void prints() {
        s.open({pdf});
        s.key(Qt::Key_P, cmd);
        QTRY_VERIFY(s.ask("space.prism.printing.sheets !== null").toBool());
        QCOMPARE(s.ask("space.prism.printing.sheets.count").toInt(), 3);
        QTRY_VERIFY(!s.ask("space.prism.printing.busy").toBool());
        QTest::qWait(400);
        const auto made = s.ask("space.prism.printing.sheets.leafAt(0)");
        QTest::qWait(1500);
        QCOMPARE(s.ask("space.prism.printing.sheets.leafAt(0)"), made); // made once, and then nothing goes on
        s.click("4");
        QTRY_COMPARE(s.ask("space.prism.printing.sheets.count").toInt(), 1);
        QTest::qWait(300);
        QVERIFY(s.picture("sheet-print4"));
        s.click("Print");
        QTRY_COMPARE(s.printers->jobs.size(), 1);
        QCOMPARE(s.printers->jobs[0].printer, QString("Paper Mill"));
        QVERIFY(s.printers->last.startsWith("%PDF"));
        QTRY_VERIFY(!s.sheet());
    }
    void signs() {
        s.open({pdf});
        s.run("sign");
        QTRY_VERIFY(s.sheet());
        QTest::qWait(300);
        QQuickItem* field = nullptr;
        QTRY_VERIFY((s.breathe(), field = s.seek([](QQuickItem* i) { return i->inherits("InkItem"); })));
        const auto at = field->mapToScene({0, 0}).toPoint();
        s.pull(at + QPoint(60, 120), at + QPoint(220, 60));
        s.pull(at + QPoint(220, 60), at + QPoint(300, 130));
        QTest::qWait(100);
        QVERIFY(s.picture("sheet-signed"));
        s.click("Done");
        QTRY_VERIFY(!s.sheet());
        QCOMPARE(s.prism().signatures().size(), 1);
        QCOMPARE(s.prism().seals(), QString("encrypted"));
        QTest::qWait(300);
        s.click(s.spot(0, 200, 400));
        QCOMPARE(s.folio()->marksOf(s.folio()->currentLeaf()).size(), 1);
        QVERIFY(s.picture("window-signed"));
    }
    void redacts() {
        const auto mine = s.put("secret.pdf", Paper::usual());
        s.open({mine});
        s.run("tool:redact");
        s.pull(s.spot(0, 70, 186), s.spot(0, 240, 204));
        QVERIFY(s.folio()->hasSeals());
        QVERIFY(s.picture("window-redact"));
        s.key(Qt::Key_S, cmd);
        QTRY_VERIFY(s.sheet());
        QTest::qWait(250);
        s.click("Remove and Save");
        s.still();
        QTRY_VERIFY(!s.folio()->dirty());
        const auto again = Folio::load(mine, {}, nullptr);
        Folio      f({again}, nullptr);
        QVERIFY(!f.textOf({f.leafAt(0)}).contains("KRYPTON"));
        QVERIFY(f.textOf({f.leafAt(0)}).contains("Nothing to hide"));
    }
    void panelsAndGlass() {
        s.open({red, blue});
        s.key(Qt::Key_I, cmd);
        QTRY_VERIFY(s.word("Name").x() > 0 || s.word("Kind").x() > 0 || s.word("File").x() > 0);
        QVERIFY(s.picture("window-info"));
        s.key(Qt::Key_P, cmd | option);
        QTest::qWait(150);
        QVERIFY(s.ask("space.picking").toBool());
        s.click(s.spot(0, 300, 20));
        QTest::qWait(100);
        QVERIFY(s.picture("window-colour"));
        s.run("colours");
        s.key(Qt::Key_QuoteLeft);
        QVERIFY(s.ask("space.loupe").toBool());
        QTest::mouseMove(s.window(), s.spot(0, 160, 100));
        QTest::qWait(400);
        QVERIFY(s.picture("window-loupe"));
        s.key(Qt::Key_Escape);
        QVERIFY(!s.ask("space.loupe").toBool());
        s.run("compare");
        QTest::qWait(300);
        QVERIFY(s.picture("compare-beside"));
        s.key(Qt::Key_2);
        QTest::qWait(200);
        QVERIFY(s.picture("compare-slide"));
        s.key(Qt::Key_3);
        QTest::qWait(400);
        QVERIFY(s.picture("compare-differ"));
        s.key(Qt::Key_Escape);
        QTest::qWait(100);
        QCOMPARE(s.folio()->current(), 0);
        s.key(Qt::Key_Right);
        QTRY_COMPARE(s.folio()->current(), 1);
        s.run("slides");
        QTest::qWait(300);
        s.key(Qt::Key_Right);
        QCOMPARE(s.folio()->current(), 0);
        s.key(Qt::Key_Escape);
        QTest::qWait(100);
        QVERIFY(s.window()->visibility() == QWindow::Windowed);
    }
    void backAfterARestart() {
        const Again again(home().path() + "/again");
        const auto  other = s.put("again.png", encoded(plain(50, 40, Qt::red), "png"));
        s.open({red, blue});                                   // two pictures in one tab
        QTRY_COMPARE(s.folio()->count(), 2);
        s.folio()->setCurrent(1);
        s.ask("space.open(['" + pdf + "'])");
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 2);
        s.ask("space.open(['" + other + "'])");
        QTRY_COMPARE(s.ask("space.tabs.count").toInt(), 3);
        s.ask("space.tab = 1");
        QTRY_VERIFY_WITH_TIMEOUT(again.kept().size() == 1 && again.kept()[0].toArray().size() == 3 && again.kept()[0].toArray()[1].toObject()["here"].toBool(), 5000);
        QVERIFY(again.begins());
        s.start({});
        QTRY_COMPARE_WITH_TIMEOUT(s.ask("space.tabs.count").toInt(), 3, 10000);
        QTRY_COMPARE(s.ask("space.tab").toInt(), 1);
        QCOMPARE(s.windows().size(), 1);
        QCOMPARE(s.folio()->path(), pdf);
        s.ask("space.tab = 0");
        QCOMPARE(s.folio()->count(), 2);
        QCOMPARE(s.folio()->path(), blue);
    }
    void staysPaused() {                                       // the next one by hand does not set a paused show going again
        s.open({pdf});
        s.ask("space.prefer({ seconds: 1 })");
        s.run("slides");
        QTRY_COMPARE_WITH_TIMEOUT(s.folio()->current(), 1, 6000); // by itself
        s.key(Qt::Key_Space);
        const int at = s.folio()->current();
        s.key(Qt::Key_Right);
        const int next = (at + 1) % s.folio()->count();
        QCOMPARE(s.folio()->current(), next);
        QTest::qWait(1500);
        QCOMPARE(s.folio()->current(), next);
        s.key(Qt::Key_Space);                                  // and it goes on when it is asked to
        QTRY_VERIFY_WITH_TIMEOUT(s.folio()->current() != next, 6000);
        s.key(Qt::Key_Escape);
        s.ask("space.prefer({ seconds: 5 })");
    }
    void keepsTheLight() {                                     // the next picture comes before the slider rests: what it did stays
        s.open({s.put("dim.png", encoded(plain(60, 40, Qt::gray), "png")), s.put("next.png", encoded(plain(50, 40, Qt::red), "png"))});
        QTRY_COMPARE(s.folio()->count(), 2);
        const auto first = s.folio()->currentLeaf();
        s.key(Qt::Key_C, cmd | Qt::ShiftModifier);
        QTest::qWait(400);
        auto* const slide = s.seek([](QQuickItem* i) { return i->property("name").toString() == "Exposure" && i->property("rest").isValid(); });
        QVERIFY(slide);
        QTest::mouseClick(s.window(), Qt::LeftButton, {}, slide->mapToScene({slide->width() * 0.8, slide->height() / 2}).toPoint());
        s.ask("space.folio.current = 1");
        QTest::qWait(500);
        QVERIFY(s.folio()->currentLeaf() != first);
        QVERIFY(s.folio()->leafFacts(first)["light"].toMap()["exposure"].toDouble() > 0.5);
        QVERIFY(s.folio()->leafFacts(s.folio()->currentLeaf())["light"].toMap().isEmpty());
        QTest::mouseClick(s.window(), Qt::LeftButton, {}, slide->mapToScene({slide->width() * 0.8, slide->height() / 2}).toPoint());
        s.ask("space.keepTyped()");                            // what happens first when it is saved or closed
        QVERIFY(s.folio()->leafFacts(s.folio()->currentLeaf())["light"].toMap()["exposure"].toDouble() > 0.5);
        s.key(Qt::Key_C, cmd | Qt::ShiftModifier);
    }
    void wantsThePassword() {                                  // it was asked for: without one, nothing is written
        s.open({pdf});
        const auto to = s.path("locked.pdf");
        int        asked = 0;
        s.prism().chooser()->pretend = [&](const QString&, const QString&) { ++asked; return QStringList{QUrl::fromLocalFile(to).toString()}; };
        s.ask("space.sheet('export', { format: 'pdf' })");
        QTest::qWait(500);
        s.click("Require Password to Open");
        s.click("Export…");
        s.still();
        QCOMPARE(asked, 0);
        QVERIFY(s.sheet());
        s.type("moon");
        s.click("Export…");
        s.still();
        QTRY_VERIFY(QFile::exists(to));
        QFile f(to);
        QVERIFY(f.open(QIODevice::ReadOnly) && f.readAll().contains("/Encrypt"));
    }
    void outsideChanges() {
        const auto mine = s.put("other.png", encoded(plain(50, 40, Qt::red), "png"));
        s.open({mine});
        QTest::qWait(30);
        s.put("other.png", encoded(plain(70, 40, Qt::green), "png"));
        QTRY_COMPARE_WITH_TIMEOUT(s.folio()->sizes()[0].toDouble(), 70., 6000);
        QVERIFY(!s.folio()->dirty());
        QFile::remove(mine);
        QTRY_COMPARE_WITH_TIMEOUT(s.ask("space.doc.gone").toString(), QString("gone"), 6000);
        QCOMPARE(s.folio()->count(), 1);
    }
};

int main(int argc, char** argv) { return onStage<WindowTest>(argc, argv); }
#include "window_test.moc"
