// What stands between the windows and the programs: the player, the editor, the queue, the recorder. The engine and the
// programs are pretended ones.
#include "Bus.hpp"
#include "Cutter.hpp"
#include "Ground.hpp"
#include "Loudness.hpp"
#include "Media.hpp"
#include "Photon.hpp"

#include <QQuickImageProvider>
#include <QThread>
#include <QTimer>
#include <QSignalSpy>
#include <QTest>
#include <cmath>

class ModelTest : public QObject {
    Q_OBJECT
    Ground ground;

    Pretend* engine(Player* p) { return static_cast<Pretend*>(p->engine()); }
    void     open(Player* p, const QStringList& what, bool play = false) {
        p->ready(true);
        p->load(what, play);
        QTRY_VERIFY(p->open() || !p->trouble().isEmpty());
    }
    static QString called(Pretend* e, const char* name) {      // the last command of this name
        for (auto i = e->asked.size() - 1; i >= 0; --i)
            if (e->asked[i].value(0) == name) {
                QStringList all;
                for (const auto& w : e->asked[i]) all << w.toString();
                return all.join(' ');
            }
        return {};
    }

  private slots:
    void chaptersFollowTheCut() {
        Memory memory(ground.home.filePath("m2.json"));
        Player p(&memory);
        p.ready(true);
        p.load({ground.film("Chapters.mp4", R"({"length": 300, "chapters": [{"title": "One", "time": 0}, {"title": "Two", "time": 100}, {"title": "Three", "time": 200}]})")});
        QTRY_VERIFY(p.open());
        QTRY_VERIFY(p.cutter()->can());
        QVERIFY(p.cutter()->removeRange(50, 150));             // the second one is cut away
        QTRY_COMPARE(p.length(), 200.);
        QCOMPARE(p.chapters().size(), 2);
        QCOMPARE(p.chapters()[1].toMap()["time"].toDouble(), 100.);
        QVERIFY(p.cutter()->set(1, "speed", 2));               // and what lies in a faster part comes sooner
        QCOMPARE(p.chapters()[1].toMap()["time"].toDouble(), 75.);
        p.play(false), p.go(80);
        QCOMPARE(p.chapter(), 1);
        p.goChapter(-1);                                       // first to the start of this one …
        QTRY_COMPARE(p.at(), 75.);
        p.goChapter(-1);                                       // … and then further
        QTRY_COMPARE(p.at(), 0.);
        p.cutter()->undo(), p.cutter()->undo();
        QTRY_COMPARE(p.chapters().size(), 3);
    }
    void aShorterFile() {                                      // it was left at a place that is not there any more
        Memory memory(ground.home.filePath("m3.json"));
        const auto film = ground.film("Shorter.mp4", R"({"length": 300})");
        {
            Player p(&memory);
            p.ready(true), p.load({film});
            QTRY_VERIFY(p.open());
            p.play(false), p.go(200);
        }
        ground.film("Shorter.mp4", R"({"length": 150})");
        Player p(&memory);
        p.ready(true), p.load({film});
        QTRY_VERIFY(p.open());
        QTRY_VERIFY(p.playing() && p.at() < 5 && p.resumed() == 0);
    }
    void plays() {
        Memory memory(ground.home.filePath("m.json"));
        Player p(&memory);
        const auto a = ground.film("Film 2.mp4", R"({"length": 300, "wide": 1440, "high": 1080, "chapters": [{"title": "One", "time": 0}, {"title": "", "time": 100}]})"), b = ground.film("Film 10.mp4");
        p.load({ground.home.filePath("Film 10.mp4"), a});      // before there is a window it waits
        QVERIFY(p.loading() && !p.open());
        p.ready(true);
        QTRY_VERIFY(p.open());
        QVERIFY(p.film() && p.title() == "Film 10" && p.list().size() == 2 && p.hasNext() && p.length() == 120 && p.playing());
        p.step(1);
        QTRY_COMPARE(p.title(), QStringLiteral("Film 2"));
        QTRY_VERIFY(p.open());
        QCOMPARE(p.natural(), QSize(1440, 1080));
        QCOMPARE(p.chapters().size(), 2);
        QCOMPARE(p.chapters()[1].toMap()["title"].toString(), QStringLiteral("Chapter 2"));
        p.play(false);
        QVERIFY(!p.playing());
        p.goChapter(1);
        QCOMPARE(p.at(), 100.);
        QVERIFY(called(engine(&p), "seek").endsWith("absolute+exact"));
        p.frame(1);
        QTRY_VERIFY(std::abs(p.at() - 100.04) < 1e-6);
        p.go(500);
        QCOMPARE(p.at(), 300.);
        p.go(150);
        p.setSpeed(9);
        QCOMPARE(p.speed(), 4.);
        p.shuttle(0);
        QVERIFY(p.speed() == 1 && !p.playing());
        p.shuttle(1), p.shuttle(1);
        QVERIFY(p.speed() == 2 && p.playing());
        p.shuttle(-1);
        QVERIFY(p.speed() == 1 && engine(&p)->wanted["play-direction"] == "backward");
        p.shuttle(0);
        QVERIFY(engine(&p)->wanted["play-direction"] == "forward");
        QCOMPARE(p.timeOf("1:40"), 100.);
        p.mark("b", 50), p.mark("a", 80);
        QVERIFY(p.a() == 50 && p.b() == 80);                   // whichever comes first is A
        p.mark("");
        QVERIFY(p.a() < 0 && engine(&p)->wanted["ab-loop-a"] == "no");
    }
    void endsAndGoesOn() {
        Player     p;
        const auto a = ground.film("s/a.mp4", R"({"length": 10})"), b = ground.film("s/b.mp4", R"({"length": 10})");
        open(&p, {ground.home.filePath("s")}, true);           // a folder is all that is in it
        QCOMPARE(p.list().size(), 2);
        engine(&p)->pass(11);
        QTRY_COMPARE(p.title(), QStringLiteral("b"));
        QTRY_VERIFY(p.open() && p.playing());
        engine(&p)->pass(11);
        QTRY_VERIFY(p.ended() && !p.playing());
        p.toggle();                                            // from the end it begins again
        QVERIFY(p.playing() && p.at() < 1);
        p.setLoop("all");
        QVERIFY(p.hasNext());
        engine(&p)->pass(11);
        QTRY_COMPARE(p.title(), QStringLiteral("a"));
        QTRY_VERIFY(p.open());
        p.setLoop("one");
        engine(&p)->pass(10.5);
        QTRY_VERIFY(p.at() < 1 && p.title() == "a");
        p.setLoop("");
        p.setShuffle(true);
        QVERIFY(p.hasNext());                                  // what plays is the first of the new order
        p.shift(0, 1);
        QCOMPARE(p.index(), 1);
        p.drop(1);
        QTRY_COMPARE(p.title(), QStringLiteral("b"));
        const auto list = ground.home.filePath("s/list.m3u8");
        QVERIFY(p.saveList(list));
        p.load({list});
        QTRY_COMPARE(p.list().size(), 1);
    }
    void badFiles() {
        Player p;
        open(&p, {ground.write("broken.mp4", "no film at all")});
        QVERIFY(!p.open() && p.trouble().contains("broken"));
        open(&p, {ground.write("empty.mp4", "")});
        QTRY_VERIFY(p.trouble().contains("empty"));
        p.load({ground.home.filePath("gone.mp4")});
        QTRY_VERIFY(p.trouble().contains("not there"));
        QSignalSpy said(&p, &Player::said);
        QDir().mkpath(ground.home.filePath("nothing"));
        p.load({ground.home.filePath("nothing")});
        QCOMPARE(said.size(), 1);
        ground.film("mixed/2.mp4"), ground.write("mixed/1.mp4", "bad"), ground.write("mixed/3.mp4", "bad");
        p.load({ground.home.filePath("mixed")});
        QTRY_VERIFY(p.open() && p.title() == "2");             // one bad file does not end the evening
    }
    void remembers() {
        Memory     memory(ground.home.filePath("m2.json"));
        const auto film = ground.film("long.mp4", R"({"length": 3600})");
        {
            Player p(&memory);
            open(&p, {film});
            p.go(1200);
            p.useWord(0);
            p.play(false);
        }
        {
            Player p(&memory);
            open(&p, {film});
            QCOMPARE(p.resumed(), 1200.);
            QTRY_COMPARE(p.at(), 1200.);
            p.isPrivate = true;
            p.go(2000);
        }
        QCOMPARE(memory.of(film)["at"].toDouble(), 1200.);     // what was private is not written down
        Player p(&memory);
        p.isPrivate = true;
        open(&p, {film});
        QCOMPARE(p.resumed(), 0.);
    }
    void remembersWhenThePowerGoes() {                         // nobody closes the window then: only what is on the disk counts
        const auto film = ground.film("power.mp4", R"({"length": 3600})");
        const auto kept = [&] { return Memory().of(film)["at"].toDouble(); };
        Photon     photon;
        auto*      p = photon.make();
        open(p, {film}, true);
        QTRY_VERIFY(p->playing());
        p->go(1200);
        p->play(false);
        QTRY_COMPARE(kept(), 1200.);
        p->play(true);
        p->go(2400);
        auto* minute = p->findChild<QTimer*>("minute");
        QVERIFY(minute && minute->isActive());
        minute->start(20);
        QTRY_VERIFY(kept() >= 2400);
        p->play(false);
        QVERIFY(!minute->isActive());                          // nothing wakes up for a film that stands still
    }
    void fewPicturesForTheIsland() {
        const QDir run(Places::of(QStandardPaths::RuntimeLocation));
        for (int i = 0; i < 60; ++i) {
            QFile f(run.filePath(QString("dynos-photon-%1.jpg").arg(i)));
            QVERIFY(f.open(QIODevice::WriteOnly) && f.setFileTime(QDateTime::currentDateTime().addSecs(-1000 + i), QFileDevice::FileModificationTime));
        }
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("isle.mp4")});
        QTRY_VERIFY(!p->picturePath().isEmpty());
        QTRY_COMPARE(run.entryList({"dynos-photon-*.jpg"}).size(), 24);
        QVERIFY(QFile::exists(p->picturePath()));
    }
    void sound() {
        Player p;
        open(&p, {ground.film("a.mp4")});
        auto* e = engine(&p);
        p.setVolume(0.5);
        QVERIFY(std::abs(e->wanted["volume"].toDouble() - 50) < 1e-6);
        QVERIFY(e->wanted["af"].toList().isEmpty());
        p.setVolume(1.5);                                      // above what is normal: a filter with a limiter
        QCOMPARE(e->wanted["volume"].toDouble(), 100.);
        QVERIFY(e->wanted["af"].toList().value(0).toMap()["params"].toMap()["graph"].toString().contains("alimiter"));
        p.setVolume(1.6);
        QVERIFY(called(e, "af-command").contains("volume"));   // without building the filters again
        p.setVolume(1);
        QTRY_VERIFY(e->wanted["af"].toList().isEmpty());
        p.setSound("preset", "bass");
        QCOMPARE(p.sound()["bands"].toList().value(0).toDouble(), 6.);
        p.setSound("bands", QVariantList{0, 0, 0, 0, 0, 0, 0, 0, 0, 3});
        QCOMPARE(p.sound()["preset"].toString(), QStringLiteral("own"));
        p.setSound("delay", 0.2);
        QCOMPARE(e->wanted["audio-delay"].toDouble(), 0.2);
        p.setMuted(true);
        QVERIFY(e->wanted["mute"].toBool());
        p.setVolume(0.7);
        QVERIFY(!p.muted());
        const auto words = ground.write("a.srt", "1\n00:00:01,000 --> 00:00:02,000\nHi\n");
        p.load({words});                                       // subtitles go to the film that is open
        QVERIFY(called(e, "sub-add").contains("a.srt"));
        QCOMPARE(p.words().size(), 1);
        QVERIFY(p.open());
        p.setLettering("back", "box");
        QCOMPARE(e->wanted["sub-border-style"].toString(), QStringLiteral("background-box"));
        p.setPicture("brightness", 0.25);
        QCOMPARE(e->wanted["brightness"].toInt(), 25);
        p.setPicture("nonsense", 1);
        QVERIFY(!e->wanted.contains("nonsense"));
        p.setInspecting(true);
        QVERIFY(p.facts().size() >= 4);
        const auto kept = QVariantMap{{"sound", p.sound()}, {"picture", p.picture()}, {"lettering", p.lettering()}, {"volume", 1.8}};
        Player     q;
        q.recall(kept);
        QVERIFY(q.lettering()["back"] == "box" && q.volume() == 1 && q.sound()["preset"] == "own" && q.picture()["brightness"].toDouble() == 0);
    }

    void edits() {
        Player     p;
        const auto a = ground.film("cut.mp4"), b = ground.film("more.mp4", R"({"length": 20})");
        open(&p, {a});
        auto* c = p.cutter();
        auto* e = engine(&p);
        QTRY_VERIFY(c->can());
        QTRY_VERIFY(c->facts().contains(a));
        QVERIFY(!c->active() && !c->canUndo());
        p.go(50);
        QVERIFY(c->split(50));
        QVERIFY(c->active() && p.length() == 120);
        QVERIFY(c->set(1, "speed", 2));
        QCOMPARE(p.length(), 85.);
        p.go(60);
        QCOMPARE(e->asked.last().value(1).toDouble(), 70.);    // the engine counts the seconds of the file
        QTRY_VERIFY(std::abs(e->wanted["speed"].toDouble() - 2) < 1e-9);
        QVERIFY(std::abs(p.at() - 60) < 0.01);
        c->set(1, "fadeIn", 4);
        p.go(52);
        QVERIFY(std::abs(c->fadeAt(52) - 0.5) < 1e-9 && std::abs(e->wanted["volume"].toDouble() - 100 * std::cbrt(0.5)) < 0.5);
        c->append({b});
        QTRY_COMPARE(c->film().pieces.size(), 3);
        QCOMPARE(p.length(), 105.);
        QVERIFY(called(e, "loadfile").contains("edl://"));
        const auto before = c->film();
        c->hold(true);
        for (int i = 1; i <= 10; ++i)
            c->crop(0, 0, 1, 1 - i * 0.05);
        c->hold(false);
        QVERIFY(c->film().cropped() && c->undoName() == "Crop");
        QTRY_COMPARE(p.natural(), QSize(1920, 540));
        c->undo();                                             // the whole drag is one step
        QCOMPARE(c->film(), before);
        c->redo();
        QVERIFY(c->film().cropped());
        c->rotate(90);
        QTRY_COMPARE(p.natural(), QSize(540, 1920));
        QCOMPARE(e->wanted["video-rotate"].toInt(), 90);
        QCOMPARE(e->wanted["video-crop"].toString(), QStringLiteral("1920x540+0+0")); // in the pixels of the file
        c->flip(true);
        QVERIFY(e->wanted["glsl-shaders"].toStringList().value(0).endsWith("upside.glsl")); // it is mirrored before it is turned
        const int t = c->addTitle("Hello", 1, 5);
        QCOMPARE(t, 0);
        c->setTitle(0, {{"text", "Good evening"}, {"size", 9}});
        QVERIFY(c->film().titles[0].text == "Good evening" && c->film().titles[0].size == 0.4);
        const int blur = c->addPatch(1, 5);
        QVERIFY(blur == 0 && p.still().isNull() == false);
        c->silence(true);
        p.go(10);
        QCOMPARE(e->wanted["volume"].toDouble(), 0.);
        c->replaceSound(b);
        QTRY_VERIFY(called(e, "audio-add").contains("more.mp4"));
        QVERIFY(!c->film().silent);
        c->revert();
        QVERIFY(!c->active() && p.length() == 120);
        QVERIFY(called(e, "loadfile").contains("cut.mp4") && !called(e, "loadfile").contains("edl"));
        c->undo();
        QVERIFY(c->active());
        for (int i = 0; i < 30 && c->canUndo(); ++i)
            c->undo();
        QVERIFY(!c->active() && !c->canUndo());
    }
    void saysHowItIsSaved() {
        Player p;
        open(&p, {ground.film("save.mp4")});
        auto* c = p.cutter();
        QTRY_VERIFY(!c->facts().isEmpty());
        c->keepRange(10.7, 60);
        c->prepare();
        QTRY_VERIFY(c->saving()["ready"].toBool());
        QVERIFY(c->saving()["lossless"].toBool() && std::abs(c->saving()["moved"].toDouble() - 0.7) < 1e-6);
        QCOMPARE(c->onKeys().pieces[0].from, 10.);
        QVERIFY(c->saving()["smart"].toBool() && c->saving()["again"].toDouble() < 1.6); // exactly there, too
        c->crop(0, 0, 0.5, 0.5);
        QVERIFY(!c->saving()["ready"].toBool());
        c->prepare();
        QTRY_VERIFY(c->saving()["ready"].toBool());
        QVERIFY(!c->saving()["lossless"].toBool() && !c->saving()["why"].toString().isEmpty());
    }

    // At the end the app goes before the thread that loads pictures: what still loads there must not reach for what is gone.
    void picturesOutliveTheApp() {
        const auto film    = ground.film("end.mp4");
        auto*      fetcher = new Fetcher;
        Stills     stills(fetcher);
        const auto id = [&](int at) { return Stills::address(film, at, 90).section('/', 3); };
        std::unique_ptr<QQuickImageResponse> waits(stills.requestImageResponse(id(1), {}));
        QSignalSpy over(waits.get(), &QQuickImageResponse::finished);
        delete fetcher;
        std::unique_ptr<QThread> other(QThread::create([&] { waits->cancel(); }));
        other->start();
        QVERIFY(other->wait(5000));
        QTRY_COMPARE(over.size(), 1);                          // it says that it is over, once, or the thread would wait for it
        waits->cancel();
        std::unique_ptr<QQuickImageResponse> late(stills.requestImageResponse(id(2), {}));
        QSignalSpy none(late.get(), &QQuickImageResponse::finished);
        QTRY_COMPARE(none.size(), 1);
        QVERIFY(!late->errorString().isEmpty());
        QCoreApplication::processEvents();
        QCOMPARE(over.size(), 1);
    }
    void savesByCopying() {
        Photon photon;
        auto*  p = photon.make();
        const auto film = ground.film("cut/Long.mp4", R"({"length": 100})");
        open(p, {film});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        const auto cut = [&] {
            p->cutter()->removeRange(30.3, 50.1);
            p->cutter()->prepare();
            QTRY_VERIFY(p->cutter()->saving()["ready"].toBool());
            QVERIFY(p->cutter()->saving()["smart"].toBool());
        };
        cut();
        QSignalSpy done(photon.queue(), &Queue::finished);
        ground.clearLog();
        const auto target = ground.home.filePath("cut/Shorter.mp4");
        QCOMPARE(photon.save(p, false, target), QString());
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 20000);
        QVERIFY2(done[0][2].toString().isEmpty(), qPrintable(done[0][2].toString()));
        QVERIFY(ground.log().contains("framemd5") && !ground.log().contains("-filter_complex [0:v"));
        QFile made(target);
        QVERIFY(made.open(QIODevice::ReadOnly));
        const auto all = made.readAll();
        QVERIFY(all.contains("avcC") && !all.contains("avcCold") && all.contains("\"length\":80.2")); // it got the head for all its parts
        // What came out is not what went in: then all of it is encoded, and nobody is asked.
        qputenv("PHOTON_DIFFERS", "1");
        ground.clearLog();
        const auto again = ground.home.filePath("cut/Again.mp4");
        QCOMPARE(photon.save(p, false, again), QString());
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 2, 20000);
        qunsetenv("PHOTON_DIFFERS");
        QVERIFY2(done[1][2].toString().isEmpty() && QFile::exists(again), qPrintable(done[1][2].toString()));
        QVERIFY(ground.log().contains("concat=n=2:v=1:a=1"));
        QVERIFY(QDir(ground.home.filePath("cut")).entryList({".photon*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        // The graphics processor fails: the processor does it.
        qputenv("PHOTON_NO_CARD", "1");
        ground.clearLog();
        QCOMPARE(photon.exportTo(p, {{"hardware", true}, {"high", 480}}, ground.home.filePath("cut/Small.mp4")), QString());
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 3, 20000);
        qunsetenv("PHOTON_NO_CARD");
        QVERIFY2(done[2][2].toString().isEmpty(), qPrintable(done[2][2].toString()));
        QVERIFY(ground.log().contains("h264_vaapi") && ground.log().contains("libx264"));
        // Where dynos-render is, it encodes; where it gives up, we do.
        QFile::link(PHOTON_TOOLS, ground.home.filePath("bin/dynos-render"));
        ground.clearLog();
        QCOMPARE(photon.exportTo(p, {{"high", 480}}, ground.home.filePath("cut/Render.mp4")), QString());
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 4, 20000);
        QVERIFY2(done[3][2].toString().isEmpty() && ground.log().contains("dynos-render --codec h264") && !ground.log().contains("libx264"), qPrintable(ground.log()));
        qputenv("PHOTON_NO_RENDER", "1");
        QCOMPARE(photon.exportTo(p, {{"high", 480}}, ground.home.filePath("cut/Render 2.mp4")), QString());
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 5, 20000);
        qunsetenv("PHOTON_NO_RENDER");
        QFile::remove(ground.home.filePath("bin/dynos-render"));
        QVERIFY2(done[4][2].toString().isEmpty() && ground.log().contains("libx264"), qPrintable(done[4][2].toString()));
    }
    void goesOut() {
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("out/Holiday.mp4")});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        const auto plan = photon.plan(p, {{"high", 720}, {"quality", 70}});
        QVERIFY(plan["ready"].toBool() && plan["wide"].toInt() == 1280 && plan["bytes"].toDouble() > 0);
        QSignalSpy done(photon.queue(), &Queue::finished);
        const auto target = photon.proposal(p, "mp4", "720p");
        QVERIFY(target.endsWith("/out/Holiday 720p.mp4"));
        QCOMPARE(photon.exportTo(p, {{"high", 720}}, target), QString());
        QVERIFY(photon.queue()->busy() == 1 && !QFile::exists(target)); // nothing half-finished under this name
        QTRY_COMPARE(done.size(), 1);
        QVERIFY2(done[0][2].toString().isEmpty(), qPrintable(done[0][2].toString()));
        QVERIFY(QFile::exists(target) && photon.queue()->busy() == 0 && QDir(ground.home.filePath("out")).entryList({".photon*"}, QDir::Dirs | QDir::Hidden).isEmpty());
        QVERIFY(!photon.exportTo(p, {}, p->path()).isEmpty()); // not onto itself
        // It can be stopped, and it says what went wrong.
        qputenv("PHOTON_STEPS", "200");
        photon.exportTo(p, {}, ground.home.filePath("out/x.mp4"));
        photon.exportTo(p, {}, ground.home.filePath("out/y.mp4"));
        auto* q = photon.queue();
        QTRY_VERIFY(q->data(q->index(1), Queue::Progress).toDouble() > 0);
        q->pause(q->data(q->index(1), Queue::Id).toInt());
        QCOMPARE(q->data(q->index(1), Queue::State).toString(), QStringLiteral("paused"));
        q->pause(q->data(q->index(1), Queue::Id).toInt());
        q->stopAll();
        QTRY_COMPARE(q->busy(), 0);
        QVERIFY(!QFile::exists(ground.home.filePath("out/x.mp4")));
        qunsetenv("PHOTON_STEPS");
        qputenv("PHOTON_FAILS", "1");
        photon.exportTo(p, {}, ground.home.filePath("out/z.mp4"));
        QTRY_COMPARE(q->busy(), 0);
        QCOMPARE(q->data(q->index(3), Queue::State).toString(), QStringLiteral("failed"));
        QVERIFY(q->data(q->index(3), Queue::Trouble).toString().contains("No space left"));
        qunsetenv("PHOTON_FAILS");
        q->clear();
        QCOMPARE(q->count(), 0);
        // Too large: once more, smaller.
        qputenv("PHOTON_BYTES", "12000000");
        done.clear();
        photon.exportTo(p, {{"megabytes", 10}}, ground.home.filePath("out/small.mp4"));
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 10000);
        qunsetenv("PHOTON_BYTES");
        QStringList second;
        for (const auto& l : ground.log().split('\n'))
            if (l.contains("-pass 2")) second << l;
        QVERIFY(second.size() == 2 && second[0] != second[1]);
        // Frames go into a folder.
        done.clear();
        QCOMPARE(photon.exportTo(p, {{"kind", "frames"}, {"to", "jpg"}, {"every", 10}}, ground.home.filePath("out/Frames")), QString());
        QTRY_COMPARE(done.size(), 1);
        QCOMPARE(QDir(ground.home.filePath("out/Frames")).entryList(QDir::Files).size(), 3);
        QVERIFY(!photon.exportTo(p, {{"kind", "frames"}, {"to", "jpg"}}, ground.home.filePath("out/Frames")).isEmpty());
        const auto picture = photon.savePicture(p, {});
        QVERIFY(picture.endsWith(".png") && QImage(picture).size() == QSize(1920, 1080));
        photon.queue()->check();
        QTRY_VERIFY(photon.queue()->checked());
        QCOMPARE(photon.queue()->hardware(), QStringList{"h264"});
    }
    void goesOnWhileItLoads() {                                // cut, and at once a click elsewhere on the line
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("hasty.mp4")});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        QVERIFY(p->cutter()->removeRange(6, 12));
        p->go(50);
        QTRY_COMPARE(p->engine()->get("time-pos").toDouble(), 50.);
        QCOMPARE(p->at(), 50.);
        QVERIFY(p->cutter()->removeRange(20, 25));
        p->go(30, false), p->go(31, false);                    // dragged
        QTRY_COMPARE(p->engine()->get("time-pos").toDouble(), 31.);
        p->go(32);
        QTRY_COMPARE(p->engine()->get("time-pos").toDouble(), 32.);
    }
    void newFiltersKnowTheNumbers() {                          // the engine makes them anew for each film, each voice and each edit
        Photon photon;
        auto*  p = photon.make();
        auto*  e = static_cast<Pretend*>(p->engine());
        const auto bass  = [&](double v) { p->setSound("bands", QVariantList{v, 0., 0., 0., 0., 0., 0., 0., 0., 0.}); };
        const auto given = [&] { return e->wanted["af"].toList().value(0).toMap()["params"].toMap()["graph"].toString().section("equalizer@b0=", 1).section(',', 0, 0); };
        open(p, {ground.film("one.mp4"), ground.film("two.mp4")});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        bass(3);
        QVERIFY(given().endsWith("g=3.00"));
        bass(4);
        QVERIFY(given().endsWith("g=3.00") && std::any_of(e->asked.begin(), e->asked.end(), [](const QVariantList& c) { return c.value(0) == "af-command" && c.contains("4.00"); })); // the one that runs is only told
        p->pick(1);
        QVERIFY2(given().endsWith("g=4.00"), qPrintable(given()));
        bass(5);                                               // while it is being opened there is none that could be told
        QVERIFY(given().endsWith("g=5.00"));
        QTRY_VERIFY(p->open() && !p->cutter()->facts().isEmpty());
        bass(6), p->useVoice(1);
        QVERIFY(given().endsWith("g=6.00"));
        bass(7);
        QVERIFY(given().endsWith("g=6.00") && p->cutter()->removeRange(5, 10) && given().endsWith("g=7.00"));
    }
    void keepsWhatLiesBeside() {                               // music and subtitles of their own: the engine forgets them with every edit
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("beside.mp4")});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        const auto music = ground.film("music.mp4", R"({"length": 200})"), words = ground.write("said.srt", "1\n00:00:02,000 --> 00:00:03,000\nEarly\n\n2\n00:00:20,000 --> 00:00:21,000\nLate\n");
        const auto also = ground.write("also.srt", "1\n00:00:01,000 --> 00:00:02,000\nAlso\n");
        p->addWords(also), p->addWords(words);
        QTRY_COMPARE(p->words().size(), 2);
        p->cutter()->replaceSound(music);
        const auto heard = [&] { return p->voices().last().toMap(); };
        for (int i = 0; i < 2; ++i) {                          // twice: from what is moved nothing is moved again
            QVERIFY(p->cutter()->removeRange(5, 10));
            QTest::qWait(50);                                  // it is opened anew
            QTRY_VERIFY(p->words().size() == 2 && heard()["external"].toBool() && heard()["on"].toBool());
            const auto w = p->words()[1].toMap();              // in their order, whatever the engine makes of it
            QVERIFY(w["on"].toBool() && w["file"].toString() == words && w["name"].toString() == "said");
            QVERIFY(!p->words()[0].toMap()["on"].toBool() && p->words()[0].toMap()["file"].toString() == also);
            const auto shown = called(static_cast<Pretend*>(p->engine()), "sub-add").section(' ', 1, -2);
            QVERIFY(shown != words);
            QFile f(shown);
            QVERIFY(f.open(QIODevice::ReadOnly));
            const auto text = f.readAll();
            QVERIFY2(text.contains("00:00:02,000 --> 00:00:03,000\nEarly") && text.contains(i ? "00:00:10,000 --> 00:00:11,000\nLate" : "00:00:15,000 --> 00:00:16,000\nLate"), text.constData());
        }
        QCOMPARE(p->length(), 110.);                           // the first cut came before the music was known: it is still there
        QCOMPARE(p->cutter()->film().sound, music);
        p->useWord(0);                                         // and what was switched off stays so
        p->cutter()->undo(), p->cutter()->undo(), p->cutter()->undo();
        QTest::qWait(50);
        QTRY_VERIFY(p->words().size() == 2 && p->length() == 120.);
        QVERIFY(!p->words()[0].toMap()["on"].toBool() && !p->words()[1].toMap()["on"].toBool());
        QVERIFY(called(static_cast<Pretend*>(p->engine()), "sub-add").contains(words));
    }
    void savesWhatIsStillBeingRead() {                         // it is cut and saved before anything is known about the film
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("slow.mp4", R"({"slow": 400})")});
        QVERIFY(p->cutter()->facts().isEmpty() && p->cutter()->removeRange(5, 10));
        p->cutter()->prepare();
        QVERIFY(!p->cutter()->saving()["ready"].toBool());
        QTRY_VERIFY(p->cutter()->saving()["ready"].toBool());
        QVERIFY2(p->cutter()->saving()["smart"].toBool(), qPrintable(p->cutter()->saving()["why"].toString()));
    }
    void savesOverTheOriginal() {
        Photon     photon;
        auto*      p    = photon.make();
        const auto path = ground.film("own/Me.mp4");
        open(p, {path});
        QTRY_VERIFY(!p->cutter()->facts().isEmpty());
        p->cutter()->keepRange(0, 50);
        QVERIFY(p->cutter()->unsaved());
        QCOMPARE(photon.save(p, true, path), QString());
        QTRY_COMPARE(photon.queue()->busy(), 0);
        QTRY_VERIFY2(!p->cutter()->active() && p->open() && std::abs(p->length() - 50) < 0.01, qPrintable(QStringLiteral("%1 %2 %3 %4").arg(p->cutter()->active()).arg(p->open()).arg(p->length()).arg(photon.queue()->data(photon.queue()->index(0), Queue::Says).toString())));
    }
    void bars() {
        Photon photon;
        auto*  p = photon.make();
        open(p, {ground.film("wide.mp4", R"({"length": 60, "bars": true})")});
        photon.findBars(p);
        QTRY_VERIFY(!p->picture()["bars"].toList().isEmpty());
        QVERIFY(std::abs(p->natural().height() - 810) <= 6);
        photon.findBars(p);                                    // and back
        QCOMPARE(p->natural(), QSize(1920, 1080));
    }

    void records() {
        Photon photon;
        auto*  r = photon.recorder();
        r->prepare("sound");
        QTRY_COMPARE(r->microphones().size(), 2);
        QTRY_VERIFY(r->rms() > -100);                          // it is heard before it is recorded
        r->set("countdown", 0);
        QSignalSpy saved(r, &Recorder::saved);
        r->start();
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTRY_VERIFY(r->bytes() > 0 && r->past().size() > 3);
        r->pause(true);
        const double stood = r->seconds();
        QTest::qWait(300);
        QCOMPARE(r->seconds(), stood);
        r->pause(false);
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTest::qWait(200);
        QVERIFY(r->seconds() > stood);
        r->finish();
        QTRY_COMPARE(saved.size(), 1);
        QVERIFY2(saved[0][1].toString().isEmpty(), qPrintable(saved[0][1].toString()));
        QVERIFY(saved[0][0].toString().endsWith(".m4a") && QFile::exists(saved[0][0].toString()) && r->state().isEmpty());
        QVERIFY(ground.log().contains("-f concat"));           // two pieces, put together
        QCOMPARE(QDir(Recorder::place("sound")).entryList({".photon*"}, QDir::Dirs | QDir::Hidden), QStringList());
    }
    void recordsTheScreen() {
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "x");
        Photon photon;
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        auto* r = photon.recorder();
        r->prepare("screen");
        QTRY_COMPARE(photon.desktop()->screens().size(), 2);
        QCOMPARE(photon.desktop()->windows().size(), 1);       // not our own, and none of another desktop
        QCOMPARE(photon.desktop()->screens()[0].toMap()["wide"].toInt(), 1280);
        r->set("countdown", 0), r->set("system", true), r->set("microphone", "usb.mic");
        r->choose("region");
        QTRY_COMPARE(r->shot()["what"].toString(), QStringLiteral("region"));
        QSignalSpy saved(r, &Recorder::saved);
        r->start();
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QTRY_VERIFY(r->bytes() > 0);
        r->finish();
        QTRY_COMPARE(saved.size(), 1);
        const auto log = ground.log();
        QVERIFY(log.contains("-g 100,120 640x360") && log.contains("--audio=photon_mix.monitor") && log.contains("module-null-sink") && log.contains("unload-module"));
        QVERIFY(log.contains("hl.bind(\"SUPER + CTRL + Escape\"") && log.contains("hl.unbind("));
        QTRY_VERIFY(photon.queue()->hardware().contains("h264"));
        // The graphics processor encodes; when it fails at once, the processor takes over and the recording goes on.
        qputenv("PHOTON_NO_CARD", "1");
        ground.clearLog();
        r->prepare("screen");
        r->set("microphone", ""), r->set("system", false);
        r->start();
        QTRY_VERIFY(ground.log().contains("format=yuv420p"));
        QCOMPARE(r->state(), QStringLiteral("recording"));
        QVERIFY(ground.log().contains("h264_vaapi"));
        QTRY_VERIFY(r->bytes() > 0);
        r->finish();
        QTRY_COMPARE(saved.size(), 2);
        QVERIFY2(saved[1][1].toString().isEmpty(), qPrintable(saved[1][1].toString()));
        qunsetenv("PHOTON_NO_CARD");
        r->prepare("screen");
        QVERIFY(r->windowRecorder());
        r->choose("window");
        QTRY_COMPARE(r->shot()["address"].toString(), QStringLiteral("0x5a"));
        r->start();
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        r->giveUp();                                           // nothing is kept
        QTRY_COMPARE(r->state(), QStringLiteral("ready"));
        r->close();
        QTRY_VERIFY(r->state().isEmpty());
        QCOMPARE(QDir(Recorder::place("screen")).entryList({".photon*"}, QDir::Dirs | QDir::Hidden), QStringList());
    }
    // Between "Record" and the first picture other answers still come in: the list of microphones, a switch. None of them may
    // take the recorder away from what was asked for.
    void nothingComesBetween() {
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "x");
        Photon photon;
        qunsetenv("HYPRLAND_INSTANCE_SIGNATURE");
        auto*      r = photon.recorder();
        QSignalSpy saved(r, &Recorder::saved);
        int        times = 0;
        for (const auto* kind : {"sound", "screen"}) {
            r->prepare(kind);
            QTRY_COMPARE(r->microphones().size(), 2);
            r->set("countdown", 0), r->set("what", "screen"), r->set("system", false), r->set("microphone", "usb.mic");
            QTRY_VERIFY(r->rms() > -100);                      // something of ours listens, and must be ended first
            r->start();
            r->start();                                        // pressed twice is pressed once
            r->set("mirror", ++times % 2 == 1);                // it would listen again
            QTRY_COMPARE(r->state(), QStringLiteral("recording"));
            QTRY_VERIFY(r->bytes() > 0);
            r->finish();
            QTRY_COMPARE(saved.size(), times);
            QVERIFY2(saved.last()[1].toString().isEmpty(), qPrintable(saved.last()[1].toString()));
            QCOMPARE(QDir(Recorder::place(kind)).entryList({".photon*"}, QDir::Dirs | QDir::Hidden), QStringList());
        }
        // Closed while the sounds are still being put together: nothing begins behind the back, and no mixer stays.
        r->prepare("screen");
        r->set("system", true);
        ground.clearLog();
        r->start();
        r->close();
        QTRY_VERIFY(r->state().isEmpty());
        QTRY_VERIFY2(ground.log().contains(" unload-module") && ground.log().count(" unload-module") == ground.log().count(" load-module"), qPrintable(ground.log()));
        QTest::qWait(200);
        QVERIFY2(!ground.log().contains("wf-recorder") && ground.log().count(" load-module") == 1, qPrintable(ground.log()));
        QCOMPARE(QDir(Recorder::place("screen")).entryList({".photon*"}, QDir::Dirs | QDir::Hidden), QStringList());
    }
    void recordsAFilm() {
        Photon photon;
        auto*  r = photon.recorder();
        r->prepare("film");
        QCOMPARE(r->cameras().size(), 1);
        QTRY_VERIFY(r->seen());
        QTRY_VERIFY(r->peak() > -100);
        r->set("countdown", 1);
        r->start();
        QCOMPARE(r->state(), QStringLiteral("counting"));
        QCOMPARE(r->count(), 1);
        QTRY_COMPARE(r->state(), QStringLiteral("recording"));
        QVERIFY(ground.log().contains("-ss 1.00"));
        QSignalSpy saved(r, &Recorder::saved);
        r->finish();
        QTRY_COMPARE(saved.size(), 1);
        QVERIFY(saved[0][0].toString().endsWith(".mp4"));
    }
    void nothingIsLost() {
        Photon photon;
        auto*  r = photon.recorder();
        const auto left = Recorder::place("film") + "/.photon-recording-20261230-101500";
        QDir().mkpath(left);
        for (const auto* name : {"001.mkv", "002.mkv"}) {      // the power failed while it was recorded
            QFile f(left + '/' + name);
            QVERIFY(f.open(QIODevice::WriteOnly) && f.write("{\"length\": 5}") > 0);
        }
        r->findLeftovers();
        QCOMPARE(r->leftovers().size(), 1);
        QVERIFY(r->leftovers()[0].toMap()["when"].toDateTime().isValid());
        QSignalSpy saved(r, &Recorder::saved);
        r->rescue(left);
        QTRY_COMPARE(saved.size(), 1);
        QVERIFY(QFile::exists(saved[0][0].toString()) && !QDir(left).exists() && r->leftovers().isEmpty());
        r->discard(ground.home.path());                        // only what is a recording may be thrown away
        QVERIFY(QDir(ground.home.path()).exists());
    }

    void measuresSound() {
        Loudness   l;
        QSignalSpy done(&l, &Loudness::measured);
        const auto file = ground.film("loud.mp4", R"({"length": 20})");
        l.setPath(file);
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 15000);
        QVERIFY(std::abs(l.curve().length() - 20) < 0.1 && l.integrated() < 0 && l.integrated() > -60 && l.truePeak() < 0);
        const auto     before = ground.log().count("f32le");
        Loudness       again;
        again.setPath(file);
        QVERIFY(again.ready());                                // it is not measured twice
        QCOMPARE(ground.log().count("f32le"), before);
        QVERIFY(again.level(3)["rms"].toDouble() > -100);
    }
    void stills() {
        Fetcher f;
        QImage  got;
        f.want(ground.film("still.mp4"), 5, 90, false, [&](const QImage& p) { got = p; });
        QTRY_VERIFY(!got.isNull());
        QCOMPARE(got.size(), QSize(160, 90));
        int         calls = 0;
        const int   id = f.want(ground.home.filePath("still.mp4"), 6, 90, false, [&](const QImage&) { ++calls; });
        f.drop(id);
        QTest::qWait(300);
        QCOMPARE(calls, 0);
        QImage before, late;                                   // the picture is one from before that time, and there is one behind the last that stands by itself
        const auto sparse = ground.film("sparse.mp4", R"({"length": 70, "keys": 60})");
        f.want(sparse, 40, 90, false, [&](const QImage& p) { before = p; }), f.want(sparse, 65, 90, false, [&](const QImage& p) { late = p; });
        QTRY_VERIFY(!before.isNull() && !late.isNull());
        QCOMPARE(before.pixel(5, 5), QColor::fromHsv(0, 90, 170).rgb());
        QCOMPARE(late.pixel(5, 5), QColor::fromHsv(180, 90, 170).rgb());
        f.want("/nowhere.mp4", 6, 90, false, [&](const QImage& p) { calls += p.isNull(); });
        QTRY_COMPARE(calls, 1);
    }
    void tellsTheIsland() {
        Photon photon;
        auto*  p = photon.make();
        Mpris  m(photon.recorder());
        QCOMPARE(m.all()["PlaybackStatus"].toString(), QStringLiteral("Stopped"));
        m.setPlayer(p);
        open(p, {ground.film("Isle.mp4")}, true);
        auto all = m.all();
        QVERIFY(all["PlaybackStatus"] == "Playing" && all["CanSeek"].toBool() && m.metadata()["xesam:title"] == "Isle" && m.metadata()["mpris:length"].toLongLong() == 120'000'000);
        photon.setPrivate(true);
        QVERIFY(m.metadata()["xesam:title"] == "Private" && !m.metadata().contains("xesam:url"));
        photon.setPrivate(false);
        const auto before = m.all();
        p->play(false);
        QCOMPARE(Mpris::changes(before, m.all()).keys(), QStringList{"PlaybackStatus"});
        MprisPlayer bus(&m);
        bus.PlayPause();
        QVERIFY(p->playing());
        bus.SetPosition(QDBusObjectPath("/wrong"), 5'000'000);
        QVERIFY(p->at() < 4);
        bus.SetPosition(m.metadata()["mpris:trackid"].value<QDBusObjectPath>(), 50'000'000);
        QCOMPARE(p->at(), 50.);
        bus.setVolume(5);
        QCOMPARE(p->volume(), 1.);
        bus.Stop();
        QVERIFY(!p->playing() && p->at() == 0);
    }
    void whatIsAskedFor() {
        const auto o = Bus::orders({"--record", "sound", "a b.mp4", "file:///x%20y.mp4", "https://h/f.mp4", "--stop"});
        QVERIFY(o.record == "sound" && o.stop && o.open.size() == 3 && o.open[1] == "/x y.mp4" && o.open[0].startsWith('/') && o.open[2] == "https://h/f.mp4");
        Photon     photon;
        Instance   bus(photon);
        QSignalSpy record(&photon, &Photon::recordWanted);
        bus.Record("anything"), bus.Record("screen");
        QCOMPARE(record.size(), 1);
        bus.setParent(nullptr);
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    ModelTest       test;                                      // first the ground, then the application
    QGuiApplication app(argc, argv);
    return QTest::qExec(&test, argc, argv);
}
#include "model_test.moc"
