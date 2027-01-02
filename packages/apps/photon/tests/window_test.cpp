// Photon as the user meets it: windows, keys, menus, the bench for cutting, sheets, recording.
#include "../../common/tests/Again.hpp"
#include "Cutter.hpp"
#include "Player.hpp"
#include "Queue.hpp"
#include "Recorder.hpp"
#include "Stage.hpp"
#include <QJsonDocument>
#include <QJsonObject>
#include <QQmlComponent>

class WindowTest : public QObject {
    Q_OBJECT
    Stage&  s;
    Ground& g;
    Player* player() { return s.ask("player").value<Player*>(); }
    void    open(const QStringList& films) {
        s.start(films);
        QTRY_VERIFY(player()->open());
        QTest::qWait(60);
    }
    // All words on the screen of a window.
    static void words(QQuickItem* in, QStringList* to) {
        if (in->inherits("QQuickText"))
            *to << in->property("text").toString();
        for (auto* c : in->childItems())
            words(c, to);
    }

  public:
    explicit WindowTest(Stage& stage) : s(stage), g(stage.ground) {}

  private slots:
    void cleanup() {
        s.stop();
        QVERIFY2(s.warnings.isEmpty(), qPrintable(std::exchange(s.warnings, {}).join('\n')));
    }

    void everyEntryDoesSomething() {
        open({g.film("a.mp4", R"({"length": 120, "chapters": [{"title": "One", "time": 0}, {"title": "Two", "time": 60}]})")});
        const auto wrong = s.inside(R"JS((() => {
            const wrong = [], keys = {}, all = Menus.all(theatre.state)
            const walk = (items, bar) => { for (const i of items) {
                if (i.items) { walk(i.items, bar); continue }
                if (i.line || i.heading) continue
                if (!i.id || !Deeds.ACTS[i.id.indexOf(":") < 0 ? i.id : i.id.slice(0, i.id.indexOf(":"))]) wrong.push("nobody does " + i.id + " (" + i.label + ")")
                if (!i.label) wrong.push(i.id + " has no name")
                for (const k of bar ? [i.key].concat(i.also || []) : []) if (k) { if (keys[k]) wrong.push(k + " twice"); keys[k] = true }
            } }
            for (const m of all) walk(m.items, true)
            walk(Menus.short(theatre.state))
            // What a menu says about a key is what the key does.
            const says = items => items.forEach(i => { if (i.items) says(i.items); else if (i.key && !i.id.startsWith("chapter:")) { const real = Menus.find(all, i.key); if (!real || real.id !== i.id) wrong.push(i.label + " is not on " + i.key) } })
            for (const m of all) says(m.items)
            says(Menus.short(theatre.state))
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
        open({g.film("a.mp4")});
        const auto ours = s.inside("(() => { const all = []; for (const m of Menus.all(theatre.state)) for (const i of m.items) for (const k of [i.key].concat(i.also || [])) if (k) all.push(k); return all })()").toStringList();
        QVERIFY(ours.size() > 30);
        for (const auto& k : ours)
            QVERIFY2(!taken.contains(k), qPrintable(k));
    }
    void nobodyReadsCtrl() {                                   // a law of dynOS: ⌘, and ⌃ where it must be
        open({g.film("a.mp4")});
        for (const auto* id : {"keys", "edit", "export", "panel:sound", "panel:words", "panel:picture", "panel:info"}) {
            s.run(id);
            QTest::qWait(60);
        }
        QStringList all;
        words(s.window()->contentItem(), &all);
        QVERIFY(all.size() > 150);
        for (const auto& w : std::as_const(all))
            QVERIFY2(!w.contains("ctrl", Qt::CaseInsensitive), qPrintable(w));
        for (const auto& folder : {QStringLiteral(PHOTON_SOURCE "/qml"), QStringLiteral(PHOTON_SOURCE "/model"), QStringLiteral(PHOTON_SOURCE "/core")})
            for (const auto& name : QDir(folder).entryList(QDir::Files)) {
                if (name == "Desktop.cpp")                     // the compositor calls the key so; nobody reads that
                    continue;
                QFile f(folder + '/' + name);
                QVERIFY(f.open(QIODevice::ReadOnly));
                static const QRegularExpression said("\"[^\"\\n]*\\bctrl\\b[^\"\\n]*\"", QRegularExpression::CaseInsensitiveOption);
                QVERIFY2(!said.match(QString::fromUtf8(f.readAll())).hasMatch(), qPrintable(name));
            }
    }
    void thrownAndPlaced() {                                   // Throw.js and Shape.js, by themselves
        s.start();
        g.write("stage/apps/photon-logic/Logic.qml", R"JS(import QtQuick
            import "../photon/Throw.js" as Throw
            import "../photon/Shape.js" as Shape
            import "../../shell/physics/Newton.js" as Newton
            QtObject {
                function wrong() {
                    const w = [], is = (what, name) => { if (!what) w.push(name) }
                    const roll = (x, v, marks, width) => { const s = Throw.start(x, v, marks, width); if (!s) return null; for (let i = 0; i < 6000 && !s.done; ++i) Throw.step(s, 1 / 120); return s }
                    Newton.world.amount = 1
                    is(!Throw.start(100, 40, [], 500), "put down, not thrown")
                    const free = roll(100, 600, [], 5000)
                    is(free.done && free.x > 150 && free.x < 1000, "it stops by itself: " + free.x)
                    is(Math.abs(free.x - 100 - Newton.slideAt(free.run, 99).x) < 1, "where friction ends it")
                    is(roll(100, 1200, [], 5000).x - 100 > 2 * (free.x - 100), "twice as fast goes more than twice as far")
                    const caught = roll(100, 600, [free.x - 5], 5000)
                    is(caught.done && caught.x === free.x - 5, "a notch near its end holds it: " + caught.x)
                    const passed = roll(100, 600, [140], 5000)
                    is(Math.abs(passed.x - free.x) < 1, "it rolls over a notch while it is fast")
                    is(roll(480, 3000, [], 500).x === 500 && roll(20, -3000, [], 500).x === 0, "the ends are walls")
                    is(Throw.speedOf([{ t: 0, x: 0 }, { t: 950, x: 10 }, { t: 990, x: 50 }], 1000) === 1000, "the speed of the hand")
                    Newton.world.amount = 0
                    is(!Throw.start(100, 900, [], 500), "reduced physics: it stays where it is")
                    Newton.world.amount = 1

                    const hd = Qt.size(1920, 1080), room = Qt.size(1280, 756)
                    const o = Shape.open(hd, room, 2)
                    is(o.width === 960 && o.height === 540, "a film opens at its size: " + o)
                    is(Shape.open(Qt.size(3840, 2160), room, 2).width <= 1280 * 0.8, "and leaves a part of the desktop free")
                    is(Shape.actual(hd, room, 2, 0.5).width === 480, "half size")
                    for (const n of [hd, Qt.size(1080, 1920), Qt.size(2048, 858), Qt.size(320, 240), Qt.size(64, 64)]) for (const s of [Shape.open(n, room, 2), Shape.fit(n, room), Shape.actual(n, room, 2, 2), Shape.grown(n, Qt.size(600, 400), room, 1.25)]) {
                        is(s.width <= room.width && s.height <= room.height, n + " fits: " + s)
                        is(Math.abs(s.width / s.height - n.width / n.height) < 0.02 || s.width === 340 || s.height === 192, n + " keeps its shape, if its controls have room: " + s)
                    }
                    const p = Shape.place(Qt.size(2000, 1000), 1000, 1000, false), f = Shape.place(Qt.size(2000, 1000), 1000, 1000, true)
                    is(p.x === 0 && p.y === 250 && p.width === 1000 && p.height === 500, "bars above and below")
                    is(f.x === -500 && f.y === 0 && f.width === 2000 && f.height === 1000, "or its sides cut off")

                    const screens = [{ x: 0, y: 0, wide: 1280, high: 800 }]
                    const out = (t, s) => { const a = Shape.aside(t, s, 300, 52); return !a ? "nowhere" : a.x + 300 <= t.x || a.x >= t.x + t.wide || a.y + 52 <= t.y || a.y >= t.y + t.high ? "beside" : "inside" }
                    is(out({ x: 100, y: 120, wide: 640, high: 360 }, screens) === "beside", "the key to stop is not in the film")
                    is(out({ x: 0, y: 0, wide: 1280, high: 800 }, screens) === "nowhere", "of the whole screen nothing is left")
                    is(out({ x: 0, y: 0, wide: 1280, high: 800 }, screens.concat([{ x: 1280, y: 0, wide: 1920, high: 1080 }])) === "beside", "but the other screen is free")
                    return w.join("\n")
                }
            })JS");
        QQmlComponent part(qmlEngine(s.root()), QUrl::fromLocalFile(g.home.filePath("stage/apps/photon-logic/Logic.qml")));
        std::unique_ptr<QObject> logic(part.create());
        QVERIFY2(logic, qPrintable(part.errorString()));
        QCOMPARE(s.of(logic.get(), "wrong()").toString(), QString());
    }
    void welcome() {
        s.start();
        QVERIFY(s.ask("theatre.empty").toBool());
        QVERIFY(s.word("Record the Screen").x() > 0);
        s.click("Open a File");
        QCOMPARE(s.asked()["mode"].toString(), QStringLiteral("many"));
        s.answer({g.film("Coast.mp4")});
        QTRY_VERIFY(player()->open());                         // into the window that was empty, not into another
        QCOMPARE(s.windows().size(), 1);
        QVERIFY(player()->playing() && s.ask("title").toString().startsWith("Coast"));
        s.run("open");
        s.answer({g.film("Second.mp4")});
        QTRY_COMPARE(s.windows().size(), 2);
    }
    void keysPlay() {
        open({g.film("a.mp4", R"({"length": 300})")});
        s.key(Qt::Key_Space);
        QVERIFY(!player()->playing());
        player()->go(100);
        s.key(Qt::Key_Right);
        QCOMPARE(player()->at(), 105.);
        s.key(Qt::Key_L), s.key(Qt::Key_L);
        QVERIFY(player()->playing() && player()->speed() == 2);
        s.key(Qt::Key_K);
        QVERIFY(!player()->playing());
        const double volume = player()->volume();
        s.key(Qt::Key_Down);
        QVERIFY(player()->volume() < volume);
        s.key(Qt::Key_M);
        QVERIFY(player()->muted());
        s.key(Qt::Key_G, cmd);                                 // go to a time
        QTRY_VERIFY(s.word("Go to Time").x() > 0);
        for (const auto k : {Qt::Key_2, Qt::Key_Colon, Qt::Key_0, Qt::Key_5})
            QTest::keyClick(s.window(), k == Qt::Key_Colon ? ':' : char('0' + (k - Qt::Key_0)));
        s.key(Qt::Key_Return);
        QTRY_COMPARE(player()->at(), 125.);
        s.key(Qt::Key_Space);                                  // the keys work again after the sheet
        QVERIFY(player()->playing());
    }
    void theBarFades() {
        open({g.film("a.mp4")});
        const auto light = [&] { return s.ask("theatre.light").toDouble(); };
        QTest::mouseMove(s.window(), {220, 200});              // not on the controls, where they would stay
        QVERIFY(s.inside("over.children.length").toInt() > 5);
        const auto before = s.ask("(() => { const l = frame.children; for (const c of l) for (const i of c.children) if ('lit' in i && 'minimize' in i) return i.mapToItem(null, 0, 0) })()").toPointF();
        QVERIFY(before.x() > 0);                               // the lights are found: BarFade looks for them in the same way
        QTRY_COMPARE_WITH_TIMEOUT(light(), 0., 6000);
        QVERIFY(s.named("Pause").x() < 0);
        QTest::mouseMove(s.window(), {200, 200}), QTest::mouseMove(s.window(), {240, 220});
        QTRY_COMPARE(light(), 1.);
        QVERIFY(s.named("Pause").x() > 0);
        QCOMPARE(s.ask("(() => { const l = frame.children; for (const c of l) for (const i of c.children) if ('lit' in i && 'minimize' in i) return i.mapToItem(null, 0, 0) })()").toPointF(), before);
        s.key(Qt::Key_Space);                                  // it stands still: the controls stay
        QTest::qWait(3000);
        QCOMPARE(light(), 1.);
    }
    void cuts() {
        open({g.film("a.mp4")});
        s.key(Qt::Key_Space);
        auto* c = player()->cutter();
        QTRY_VERIFY(c->can());
        s.key(Qt::Key_E, cmd);
        QVERIFY(s.ask("theatre.editing").toBool());
        QVERIFY(s.word("Done").x() > 0);
        player()->go(40);
        s.key(Qt::Key_Y, cmd);
        QCOMPARE(c->film().pieces.size(), 2);
        s.key(Qt::Key_Backspace);                              // the one that has just begun is chosen
        QCOMPARE(c->film().pieces.size(), 1);
        QTRY_COMPARE(player()->length(), 40.);
        QVERIFY(s.ask("title").toString().contains("Edited"));
        s.key(Qt::Key_Z, cmd);
        QCOMPARE(c->film().pieces.size(), 2);
        s.key(Qt::Key_Z, cmd | shift);
        QCOMPARE(c->film().pieces.size(), 1);
        // A yellow handle: pulled to the left it cuts the end.
        auto* handle = Stage::seek(s.window()->contentItem(), [](QQuickItem* i) { return i->property("handleOf").toString() == "end"; });
        QVERIFY(handle);
        const auto at = Stage::middle(handle);
        s.pull(at, at - QPoint(120, 0));
        QVERIFY(player()->length() < 39.5 && player()->length() > 5);
        s.key(Qt::Key_Z, cmd);                                 // one pull is one step
        QTRY_COMPARE(player()->length(), 40.);
        s.ask("theatre.choose('clip', 0)");                    // and so is one pull at a slider
        auto* loud = Stage::seek(s.window()->contentItem(), [](QQuickItem* i) { return i->property("label").toString() == "Sound" && i->property("lead").isValid(); });
        QVERIFY(loud);
        const auto mid = loud->mapToScene({(loud->property("lead").toDouble() + loud->width() - 50) / 2, loud->height() / 2}).toPoint();
        const auto was = c->film().pieces.first().volume;
        s.pull(mid, mid + QPoint(30, 0), 15);
        QVERIFY(c->film().pieces.first().volume > was + 0.1);
        s.key(Qt::Key_Z, cmd);
        QCOMPARE(c->film().pieces.first().volume, was);
        s.run("title"), s.run("hide");
        QVERIFY(c->film().titles.size() == 1 && c->film().patches.size() == 1);
        s.key(Qt::Key_K, cmd);
        QVERIFY(c->cropping() && s.word("Crop").x() > 0);
        s.click("1:1");
        s.key(Qt::Key_Return);
        QVERIFY(!c->cropping() && c->film().cropped());
        s.key(Qt::Key_Escape);
        QVERIFY(!s.ask("theatre.editing").toBool());

        // Closing asks, and nothing is lost by it.
        s.window()->close();
        QTRY_VERIFY(s.word("Don’t Save").x() > 0);
        QCOMPARE(s.windows().size(), 1);
        s.click("Cancel");
        QVERIFY(c->unsaved());
        s.key(Qt::Key_S, cmd);
        QTRY_VERIFY(s.word("Replace Original").x() > 0);
        QTRY_VERIFY(c->saving()["ready"].toBool());            // until then there is nothing to choose
        QTest::qWait(60);
        s.click("Save As…");
        QCOMPARE(s.asked()["mode"].toString(), QStringLiteral("save"));
        const auto to = g.home.filePath("cut.mp4");
        s.answer({to});
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(to).size() > 0, 15000);
        QTRY_VERIFY(!s.photon().queue()->busy());
        QVERIFY(g.log().contains("crop="));
        QFile cut(to);
        QVERIFY(cut.open(QIODevice::ReadOnly) && std::abs(QJsonDocument::fromJson(cut.readAll()).object()["length"].toDouble() - 40) < 0.1);
    }
    void exports() {
        open({g.film("a.mp4")});
        s.key(Qt::Key_Space);                                  // it stands still, so the bar stays
        s.key(Qt::Key_E, cmd | shift);
        QTRY_VERIFY(s.word("Moving Picture").x() > 0);
        QTRY_VERIFY(s.inside("exporting.plan.ready").toBool());
        // The window is as small as a small film: all of the sheet lies in it, and what does not fit scrolls.
        QTRY_VERIFY(s.inside("exporting.children[2].y").toDouble() >= 11);
        const auto button = s.rest("Export…");
        QVERIFY2(button.y() + 16 < s.window()->height() - 11, qPrintable(QString::number(button.y())));
        s.click("Export…");
        const auto to = g.home.filePath("out/film.mp4");
        QVERIFY(s.asked()["path"].toString().endsWith(".mp4"));
        QDir().mkpath(g.home.filePath("out"));
        s.answer({to});
        QTRY_VERIFY(s.photon().queue()->count() == 1);
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(to).size() > 0, 15000);
        QTRY_VERIFY(s.named("Exports").x() > 0);
        QTest::qWait(150);                                     // the bar has made room for it
        s.click("Exports");
        QTRY_VERIFY(s.word("Clear").x() > 0);
        QTRY_VERIFY(s.word("film.mp4").x() > 0);
        QVERIFY(s.word(Photon::size(double(QFileInfo(to).size()))).x() > 0);
        s.click("Clear");
        QCOMPARE(s.photon().queue()->count(), 0);
        s.window()->close();                                   // nothing is left to do: it may go
        QTRY_VERIFY(s.windows().isEmpty());
    }
    void exportsWhatIsStillBeingRead() {                       // the sheet is open before anything is known about the film
        open({g.film("a.mp4", R"({"slow": 1500})")});
        s.key(Qt::Key_Space);
        s.key(Qt::Key_E, cmd | shift);
        QTRY_VERIFY(s.word("Moving Picture").x() > 0);
        QTRY_VERIFY(s.photon().queue()->checked());            // nothing else will ever ask for the plan again
        QVERIFY(!s.inside("exporting.plan.ready").toBool());
        QTRY_VERIFY(s.inside("exporting.plan.ready").toBool());
    }
    void exportsAPart() {
        open({g.film("a.mp4", R"({"length": 100})")});
        s.key(Qt::Key_Space);
        s.inside("player.mark('a', 20)"), s.inside("player.mark('b', 30)");
        QVERIFY(s.ask("theatre.player.b").toDouble() == 30);
        s.key(Qt::Key_E, cmd | shift);
        QTRY_VERIFY(s.inside("exporting.plan.ready").toBool());
        s.inside("exporting.set('part', true)");
        QTRY_VERIFY(s.inside("exporting.wish.until").toDouble() == 30);
        g.clearLog();
        const auto to = g.home.filePath("out/part.mp4");
        QDir().mkpath(g.home.filePath("out"));
        s.click("Export…");
        s.answer({to});
        QTRY_VERIFY_WITH_TIMEOUT(QFileInfo(to).size() > 0, 15000);
        QVERIFY2(g.log().contains("-ss 20.000000 -t 10.000000"), qPrintable(g.log())); // that part and no more
    }
    void playlist() {
        open({g.film("a.mp4"), g.film("b.mp4"), g.film("c.mp4")});
        s.key(Qt::Key_L, cmd | option);
        QVERIFY(s.ask("theatre.playlist").toBool());
        QTest::qWait(900);
        QVERIFY(s.word("c").x() > 0);
        s.click("c");
        QTRY_COMPARE(player()->title(), QStringLiteral("c"));
        QTRY_VERIFY(player()->open());
        s.key(Qt::Key_Left, cmd | shift);
        QTest::qWait(50);
        QVERIFY(player()->index() <= 2);
    }
    void panels() {
        open({g.film("a.mp4", R"({"length":120,"tracks":[{"id":1,"type":"video","codec":"h264","selected":true},{"id":1,"type":"audio","codec":"aac","lang":"eng","selected":true,"demux-channel-count":2},{"id":2,"type":"audio","codec":"ac3","lang":"fra","selected":false,"demux-channel-count":6}]})")});
        s.ask("resize(780, 700)");
        QTest::qWait(60);
        s.key(Qt::Key_I, cmd);
        QVERIFY(s.word("Resolution").x() > 0);
        s.key(Qt::Key_2, cmd | option);
        QVERIFY(s.word("Equaliser").x() > 0);
        s.click("English");                                    // the choice opens a menu …
        QTRY_VERIFY(s.word("French  Dolby Digital, 5.1").x() > 0);
        QTest::qWait(300);                                     // it has come to rest
        s.click("French  Dolby Digital, 5.1");                                   // … and it does what it says
        QTRY_VERIFY(player()->voices()[1].toMap()["on"].toBool());
        s.key(Qt::Key_Escape);
        QCOMPARE(s.ask("theatre.panel").toString(), QString());
    }
    void damaged() {
        g.write("empty.mp4", ""), g.write("noise.mkv", "this is no film");
        s.start({g.home.filePath("empty.mp4")});
        QTRY_VERIFY(!player()->trouble().isEmpty());
        QVERIFY(s.word("“empty” is empty.").x() > 0);
        s.stop();
        s.start({g.home.filePath("noise.mkv"), g.film("good.mp4"), g.home.filePath("gone.mp4")});
        QTRY_COMPARE(player()->title(), QStringLiteral("good")); // one bad file does not end the evening
        QTRY_VERIFY(player()->open());
        g.write("notes.srt", "1\n00:00:01,000 --> 00:00:02,000\nHello\n");
        s.ask("theatre.dropped(['" + g.home.filePath("notes.srt") + "'])"); // subtitles find their film
        QTRY_COMPARE(player()->words().size(), 1);
        QVERIFY(player()->open() && player()->title() == "good");
    }
    void privately() {
        const auto film = g.film("secret.mp4", R"({"length": 600})");
        s.start();
        s.photon().setPrivate(true);
        s.ask("theatre.openHere(['" + film + "'])");
        QTRY_VERIFY(player()->open());
        player()->go(300);
        s.stop();
        s.start();
        for (const auto& r : s.photon().recent())
            QVERIFY(r.toMap()["path"].toString() != film);
    }
    void recordsSound() {
        s.start({}, "sound");
        auto* r = s.photon().recorder();
        QTRY_VERIFY(s.taker() && r->state() == "ready" && r->microphones().size() == 2);
        QVERIFY(s.windows().isEmpty() && s.taker()->title().startsWith("New Sound"));
        QTRY_VERIFY(r->rms() > -60);                           // it listens before it records
        r->set("countdown", 0);
        s.key(Qt::Key_Return, {}, s.taker());
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTRY_VERIFY(r->seconds() > 0.6);
        s.key(Qt::Key_Space, {}, s.taker());
        QTRY_COMPARE(r->state(), QStringLiteral("paused"));
        s.key(Qt::Key_Space, {}, s.taker());
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTest::qWait(400);
        s.taker()->close();                                    // ends it, and keeps it
        QTRY_COMPARE_WITH_TIMEOUT(s.windows().size(), 1, 10000);
        QTRY_VERIFY(!s.taker());
        QTRY_VERIFY(player()->open());
        QVERIFY(player()->title().startsWith("Audio Recording"));
    }
    void recordsTheScreen() {
        s.start({}, "screen");
        auto* r = s.photon().recorder();
        QTRY_VERIFY(s.taker() && r->state() == "ready");
        s.click("Part of the Screen", s.taker());
        QTRY_COMPARE(r->shot()["what"].toString(), QStringLiteral("region"));
        QTRY_VERIFY(s.word("641 × 361", s.taker()).x() > 0);
        r->set("countdown", 0);
        s.taker()->requestActivate();
        s.key(Qt::Key_Return, {}, s.taker());
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTRY_VERIFY(r->seconds() > 0.4);
        r->finish();
        QTRY_COMPARE_WITH_TIMEOUT(s.windows().size(), 1, 10000);
        QTRY_VERIFY(player()->open());
        QVERIFY(player()->title().startsWith("Screen Recording"));
    }
    void theRecordWindowHasItsShape() {                        // from its first picture on, when the compositor has not seen it yet
        for (const auto& [kind, size] : {std::pair{"film", QSize(860, 520)}, {"sound", QSize(540, 380)}, {"screen", QSize(640, 540)}}) {
            qputenv("HYPRLAND_INSTANCE_SIGNATURE", "x");
            s.start({}, kind);
            qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
            QTRY_VERIFY(s.taker() && s.photon().recorder()->state() == "ready");
            QCOMPARE(s.taker()->size(), size);
            QVERIFY(!s.of(s.taker(), "frame.sideShown").toBool()); // there is nothing to put into a side panel
            s.taker()->close();
            QTRY_VERIFY(!s.taker());
            QVERIFY(!QSettings().value("window").toSize().isValid()); // the next film does not open in this size
        }
    }
    void wishesWaitForTheWindow() {                            // the camera in the corner asks before the compositor knows it
        g.write("clients.json", "[]");
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "x");
        s.start({}, "screen");
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        QTRY_VERIFY(s.taker() && s.photon().recorder()->state() == "ready");
        g.clearLog();
        s.click("Yourself, in a corner of the screen", s.taker());
        QTest::qWait(400);
        QVERIFY(g.log().contains("hyprctl -j clients") && !g.log().contains("dispatch"));
        g.write("clients.json", R"([{"address":"0xa","at":[100,80],"size":[480,340],"title":"New Screen Recording – Photon","pid":%1,"focusHistoryID":0},{"address":"0xb","at":[300,300],"size":[200,200],"title":"Camera – Photon","pid":%1,"focusHistoryID":1}])");
        QTRY_VERIFY(g.log().contains("window.move({ x = 572, y = 572, window = \"address:0xb\" })"));
        const auto log = g.log();
        const auto big = log.indexOf("window.resize({ x = 640, y = 540, window = \"address:0xa\" })"), pin = log.indexOf("window.pin({ action = \"enable\", window = \"address:0xb\" })");
        QVERIFY(big > 0 && pin > big && log.indexOf("address:0xb\" })", pin + 70) > pin); // in the order of the wishes
        QFile::remove(g.home.filePath("clients.json"));
        s.taker()->close();
        QTRY_VERIFY(!s.taker());
    }
    void theBarComesForTheWholeWindow() {                      // also above and in the side panel, where there is no film
        open({g.film("a.mp4", R"({"length": 120})"), g.film("b.mp4")});
        s.run("playlist");
        QTest::qWait(700);                                     // the panel has come out
        QTest::mouseMove(s.window(), {500, 200});
        QTRY_VERIFY(!s.ask("theatre.shown").toBool());
        QTRY_COMPARE(s.ask("theatre.light").toDouble(), 0.);
        QTest::mouseMove(s.window(), {120, 250});
        QTest::mouseMove(s.window(), {124, 256});
        QTRY_VERIFY(s.ask("theatre.shown").toBool());
        QTest::mouseMove(s.window(), {28, 26});                // the red light: it stays as long as somebody may click on it
        QTest::qWait(3200);
        QVERIFY(s.ask("theatre.shown && player.playing").toBool());
        QTest::mouseMove(s.window(), {500, 200});
        QTRY_VERIFY(!s.ask("theatre.shown").toBool());
    }
    void backAfterARestart() {
        const Again again(g.home.filePath("again"));
        const auto  a = g.film("a.mp4"), b = g.film("b.mp4", R"({"wide": 640})");
        s.start({a, b});
        QTRY_VERIFY(player()->open());
        s.ask("player.step(1)");
        QTRY_COMPARE(player()->index(), 1);
        QTRY_VERIFY_WITH_TIMEOUT(again.kept().size() == 1 && again.kept()[0].toObject()["index"].toInt() == 1, 5000);
        QVERIFY(again.begins());
        s.start();
        QCOMPARE(s.windows().size(), 1);
        QTRY_VERIFY(player()->open());
        QCOMPARE(player()->index(), 1);
        QCOMPARE(player()->path(), b);
        QTest::qWait(200);
        QVERIFY(!player()->playing());                         // nothing makes a noise by itself
        QVERIFY(s.ask("theatre.shaped && !theatre.asLeft").toBool());
        s.photon().setPrivate(true);
        s.of(s.root(), "windows[0].player.step(-1)");
        QTRY_VERIFY_WITH_TIMEOUT(again.kept().size() == 1 && again.kept()[0].toObject()["list"].toArray().isEmpty(), 5000);
    }
    void aWindowGoesWithoutComplaints() {                      // what it shows ends after it; cleanup() looks for warnings
        open({g.film("a.mp4")});
        s.of(s.root(), "show([])");
        QTRY_COMPARE(s.windows().size(), 2);
        s.window()->close();
        QTRY_COMPARE(s.windows().size(), 1);
        QTest::qWait(100);
        // Between closing and going something changes, of which a part is only done later: another row, a new scale of the strip, a film.
        for (const QByteArray what : {"currentIndex", "zoom", "opened"}) {
            s.start({g.film("a.mp4"), g.film("b.mp4", R"({"wide": 640})")});
            QTRY_VERIFY(player()->open());
            s.of(s.root(), "show([])");
            QTRY_COMPARE(s.windows().size(), 2);
            s.run(what == "zoom" ? "edit" : "playlist");
            QTest::qWait(300);
            const QPointer<QQuickWindow> w    = s.window();
            const QPointer<Player>       p    = player();
            const QPointer<QQuickItem>   part = Stage::seek(w->contentItem(), [&](QQuickItem* i) { return i->property(what).isValid() && i->property(what == "zoom" ? "pace" : "marked").isValid(); });
            QVERIFY(part || what == "opened");
            w->close();
            QCOMPARE(s.windows().size(), 1);
            QVERIFY(w && p);
            if (what == "opened")
                emit p->opened();
            else {
                const auto was = part->property(what);
                part->setProperty(what, what == "zoom" ? 2 : was.toInt() < 0 ? 0 : -1);
                QVERIFY(part->property(what) != was);
            }
            QCoreApplication::sendPostedEvents(w, QEvent::DeferredDelete);
            QVERIFY(!w);
            QTest::qWait(100);
        }
    }
};

int main(int argc, char** argv) {
    Stage           stage;
    QGuiApplication app(argc, argv);
    WindowTest      test(stage);
    return QTest::qExec(&test, argc, argv);
}
#include "window_test.moc"
