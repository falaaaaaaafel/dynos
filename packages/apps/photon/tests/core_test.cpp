// The parts of Photon that only calculate: names and times, playlists, loudness, colours, cuts, plans.
#include "Bake.hpp"
#include "Facts.hpp"
#include "Light.hpp"
#include "Lists.hpp"
#include "Media.hpp"
#include "Memory.hpp"
#include "Sound.hpp"
#include "Take.hpp"

#include <QGuiApplication>
#include <QPainter>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QFontDatabase>
#include <QSet>
#include <QTest>
#include <cmath>
#include <random>

namespace {
    constexpr double PI = 3.14159265358979323846;
    std::vector<float> sine(double hertz, double dB, double seconds, int channels = 2, double phase = 0) {
        std::vector<float> all;
        const double       a = std::pow(10, dB / 20);
        for (int i = 0; i < int(seconds * Sound::RATE); ++i)
            for (int c = 0; c < channels; ++c)
                all.push_back(float(a * std::sin(2 * PI * hertz * i / Sound::RATE + phase)));
        return all;
    }
    Facts facts(const QString& path, double length = 100, int wide = 1920, int high = 1080, const char* video = "h264", const char* audio = "aac") {
        Facts f;
        f.path = path, f.length = length, f.size = 1e8, f.bits = 8e6, f.wide = wide, f.high = high, f.coded[0] = wide, f.coded[1] = high, f.rate = 25, f.pixel = "yuv420p", f.ticks = 12800, f.delay = 1;
        if (*video) { Stream s; s.kind = "video", s.codec = video, s.profile = "High", s.bits = 7.5e6; f.streams << s; }
        if (*audio) { Stream s; s.kind = "audio", s.codec = audio, s.channels = 2; f.streams << s; }
        return f;
    }
    QStringList last(const Plan& p) { return p.steps.last().call.arguments; }
    QString     graph(const QStringList& a) { return a.value(a.indexOf("-filter_complex") + 1); }
}

class CoreTest : public QObject {
    Q_OBJECT
  private slots:
    void initTestCase() { QStandardPaths::setTestModeEnabled(true); }

    void namesAndTimes() {
        QVERIFY(Media::isFilm("/a/B.MKV") && Media::isSound("x.Flac") && Media::isList("a.m3u8") && Media::isWords("a.srt") && !Media::isFilm("a.txt"));
        QVERIFY(Media::before("Part 2.mp4", "Part 10.mp4") && !Media::before("Part 10.mp4", "Part 2.mp4") && Media::before("a01", "a1b") && !Media::before("x", "x"));
        QCOMPARE(Media::clock(247), QStringLiteral("4:07"));
        QCOMPARE(Media::clock(3723.55, 1), QStringLiteral("1:02:03.5"));
        QCOMPARE(Media::clock(59.9999999), QStringLiteral("1:00")); // the clock of a film is not exact to the nanosecond
        QCOMPARE(Media::clock(-5), QStringLiteral("−0:05"));
        QCOMPARE(Media::clock(std::nan("")), QStringLiteral("–:––"));
        QCOMPARE(Media::seconds("1:02:03.5", 9999), 3723.5);
        QCOMPARE(Media::seconds("90", 9999), 90.);
        QCOMPARE(Media::seconds("50%", 200), 100.);
        QCOMPARE(Media::seconds("+10", 200, 50), 60.);
        QCOMPARE(Media::seconds("-10", 200, 5), 0.);
        QCOMPARE(Media::seconds("5:00", 200), 200.);
        QCOMPARE(Media::seconds("two", 200), -1.);
        QCOMPARE(Media::size(1.4e9), QStringLiteral("1.4 GB"));
        QCOMPARE(Media::size(999.6e3), QStringLiteral("1.0 MB"));
        QCOMPARE(Media::rate(12.5e6), QStringLiteral("12.5 Mbit/s"));
        QCOMPARE(Media::ratio(1920, 1080), QStringLiteral("16:9"));
        QCOMPARE(Media::ratio(1920, 804), QStringLiteral("2.39:1"));
        QCOMPARE(Media::safeName("../a/b\n"), QStringLiteral("a b").prepend(QString())); // no way out of the folder
        QCOMPARE(Media::safeName("  "), QStringLiteral("Film"));
        QVERIFY(Media::isAddress("https://a.b/c.mp4") && !Media::isAddress("/a://b") && !Media::isAddress("file:///a"));
        QVERIFY(Media::wrongAddress("https://a.b/c.mp4").isEmpty() && !Media::wrongAddress("javascript://x/y").isEmpty() && !Media::wrongAddress("a.mp4").isEmpty() && !Media::wrongAddress("http://").isEmpty());
        QTemporaryDir d;
        QCOMPARE(Media::freeName(d.path(), "Film", "mp4"), d.path() + "/Film.mp4");
        QVERIFY(QFile(d.path() + "/Film.mp4").open(QIODevice::WriteOnly));
        QCOMPARE(Media::freeName(d.path(), "Film", "mp4"), d.path() + "/Film 2.mp4");
    }

    void playlists() {
        const auto m3u = Lists::parse("#EXTM3U\r\n#EXTINF:123,One, two\r\nsub/a.mp3\r\n\r\n/b.mp3\r\nhttp://host/c.mp3\r\n#comment\r\n", "m3u", "/music");
        QCOMPARE(m3u.size(), 3);
        QCOMPARE(m3u[0], (Entry{"/music/sub/a.mp3", "One, two", 123}));
        QCOMPARE(m3u[1].path, QStringLiteral("/b.mp3"));
        QVERIFY(m3u[2].remote());
        QCOMPARE(Lists::parse("[playlist]\nTitle2=B\nFile2=b.ogg\nFile1=a.ogg\nLength1=60\n", "pls", "/m").value(0), (Entry{"/m/a.ogg", "", 60}));
        const auto x = Lists::parse("<?xml version='1.0'?><playlist xmlns='http://xspf.org/ns/0/'><trackList><track><location>file:///a%20b.mp3</location><title>T</title><duration>5000</duration></track><track><location>c%20d.mp3</location></track><track><location>http://h/a%20b.mp3</location></track></trackList></playlist>", "xspf", "/m");
        QCOMPARE(x.value(0), (Entry{"/a b.mp3", "T", 5}));
        QVERIFY(x.value(1).path == "/m/c d.mp3" && x.value(2).path == "http://h/a%20b.mp3");
        QVERIFY(Lists::parse("#EXTM3U\n#EXT-X-VERSION:3\nseg.ts\n", "m3u8", "/m").isEmpty()); // that is a film in pieces
        QVERIFY(Lists::parse(QByteArray(100000, '\xff'), "m3u", "/m").size() <= 1);
        QVERIFY(Lists::parse("<playlist><trackList><track><location>a", "xspf", "/m").size() <= 1);
        QVERIFY(Lists::read("/nowhere/at/all.m3u").isEmpty());
        auto again = m3u;
        again[1].title = "b", again[2].title = "c.mp3";        // other players get a name too
        QCOMPARE(Lists::parse(Lists::write(m3u, "/music"), "m3u8", "/music"), again);
        QVERIFY(Lists::write(m3u, "/music").contains("\nsub/a.mp3\n"));
    }

    void levels() {
        QList<Sound::Level> said;
        Sound::Meter        meter(2, 0.1, [&](const Sound::Level& l) { said << l; });
        const auto          s = sine(997, -20, 1);
        meter.feed(s.data(), qsizetype(s.size() / 2));
        QCOMPARE(said.size(), 10);
        QVERIFY(std::abs(said[4].rms - (-23.01)) < 0.02);      // a sine has 3.01 dB less than its peak
        QVERIFY(std::abs(said[4].peak - (-20)) < 0.02);
        // 12 kHz with its samples beside the tops: they reach 0.707, the curve between them 1.
        QList<Sound::Level> high;
        Sound::Meter        between(1, 0.1, [&](const Sound::Level& l) { high << l; });
        const auto          t = sine(12000, -6, 1, 1, PI / 4);
        between.feed(t.data(), qsizetype(t.size()));
        QVERIFY(std::abs(high[5].peak - (-9.01)) < 0.05);
        QVERIFY2(std::abs(high[5].truePeak - (-6)) < 0.4, qPrintable(QString::number(high[5].truePeak)));
    }
    void loudness() {                                          // EBU Tech 3341, case 1 and the gate
        Sound::Meter meter(2, 0.1, {});
        const auto   s = sine(1000, -23, 20);
        meter.feed(s.data(), qsizetype(s.size() / 2));
        QVERIFY2(std::abs(meter.loudness() - (-23)) < 0.1, qPrintable(QString::number(meter.loudness())));
        const std::vector<float> nothing(Sound::RATE * 2 * 20, 0.F);
        meter.feed(nothing.data(), Sound::RATE * 20);          // silence does not count
        QVERIFY(std::abs(meter.loudness() - (-23)) < 0.1);
        QCOMPARE(Sound::Meter(2, 0.1, {}).loudness(), Sound::SILENCE);
    }
    void curve() {
        QVERIFY(std::abs(Sound::ofByte(Sound::byteOf(-20)) - (-20)) <= 0.2);
        Sound::Curve c;
        c.loudness = -14, c.loudest = -1;
        for (int i = 0; i < 100; ++i)
            c.rms.append(char(Sound::byteOf(i < 50 ? -60 : -10))), c.peak.append(char(Sound::byteOf(i == 70 ? 0 : -20)));
        QVERIFY(c.between(0, 0.9).rms < -59 && std::abs(c.between(1.1, 1.3).rms - (-10)) < 0.3 && c.between(1.3, 1.5).peak > -0.3);
        const auto again = Sound::Curve::unpacked(c.packed());
        QCOMPARE(again.rms, c.rms);
        QVERIFY(std::abs(again.loudness - c.loudness) < 0.01);
        QVERIFY(Sound::Curve::unpacked("something else").empty() && Sound::Curve::unpacked(c.packed().left(40)).empty());
        QCOMPARE(c.between(500, 600).rms, Sound::SILENCE);
    }
    void filters() {
        QVERIFY(Sound::chain({}, 2).graph.isEmpty());
        const auto loud = Sound::chain({{"gain", 2.}}, 2);
        QVERIFY(loud.graph.contains("volume") && loud.graph.contains("alimiter")); // louder than full scale is limited, not cut off
        const auto a = Sound::chain({{"bands", QVariantList{1, 0, 0, 0, 0, 0, 0, 0, 0, 0}}}, 2), b = Sound::chain({{"bands", QVariantList{3, 0, 0, 0, 0, 0, 0, 0, 0, 0}}}, 2);
        QCOMPARE(a.shape, b.shape);                            // so it can be changed without a gap
        QVERIFY(a.graph != b.graph && !b.words.isEmpty());
        QVERIFY(Sound::chain({{"mix", "mono"}}, 2).graph.contains("pan"));
        QVERIFY(Sound::chain({{"night", true}}, 6).graph.contains("compressor"));
        for (const auto& p : Sound::presets())
            QCOMPARE(p.toMap()["bands"].toList().size(), 10);
    }

    void colours() {
        const auto red = Light::of(qRgb(255, 0, 0)), grey = Light::of(qRgb(128, 128, 128));
        QVERIFY(std::abs(red.y - 0.2126) < 1e-3 && std::abs(red.cr - 0.5) < 1e-3 && std::abs(grey.cb) < 1e-9 && std::abs(grey.y - 128 / 255.) < 1e-6);
        QImage p(100, 60, QImage::Format_RGB32);
        p.fill(QColor(255, 0, 0));
        const auto h = Light::histogram(p);
        QVERIFY(h[0][255] > 0 && h[1][0] > 0 && h[0][254] == 0);
        QVERIFY(!Light::drawHistogram(p, {200, 80}).isNull() && !Light::drawWaveform(p, {200, 80}).isNull() && !Light::drawWaveform(p, {200, 80}, true).isNull());
        const auto v  = Light::drawVectors(p, 101);
        const auto at = Light::placeOf(red, 101);
        QVERIFY(qGray(v.pixel(at.toPoint())) > qGray(v.pixel(50, 95)));
        QVERIFY(Light::drawHistogram({}, {10, 10}).size() == QSize(10, 10));
    }
    void bars() {
        QImage a(320, 180, QImage::Format_RGB32);
        a.fill(QColor(4, 4, 4));
        QPainter(&a).fillRect(0, 22, 320, 136, QColor(120, 90, 60));
        const auto r = Light::within({a, a});
        QVERIFY2(std::abs(r.y() - 22) <= 2 && std::abs(r.height() - 136) <= 4 && r.width() == 320, qPrintable(QStringLiteral("%1 %2 %3").arg(r.y()).arg(r.height()).arg(r.width())));
        QImage black(320, 180, QImage::Format_RGB32);
        black.fill(Qt::black);
        QVERIFY(Light::within({black}).isEmpty() && Light::within({}).isEmpty());
        QImage full(320, 180, QImage::Format_RGB32);
        full.fill(Qt::white);
        QVERIFY(Light::within({a, full}).isEmpty());           // one picture fills it: then those were no bars
        QPainter(&full).fillRect(0, 0, 60, 180, QColor(0, 0, 191)); // hardly any light, but no bar
        QVERIFY(Light::within({full}).isEmpty());
    }

    void cuts() {
        auto f = Film::of("/a.mp4", 100);
        QVERIFY(f.split(40) && f.pieces.size() == 2 && f.length() == 100);
        QVERIFY(!f.split(40.01));                              // nothing shorter than a frame
        QVERIFY(f.set(1, "speed", 2));
        QCOMPARE(f.length(), 70.);
        const auto p = f.at(50);
        QVERIFY(p.piece == 1 && std::abs(p.source - 60) < 1e-9 && std::abs(f.where(p) - 50) < 1e-9);
        QCOMPARE(f.at(1000).source, 100.);
        QVERIFY(f.removeRange(10, 20));
        QCOMPARE(f.length(), 60.);
        QCOMPARE(f.at(10).source, 20.);
        QVERIFY(f.move(2, 0));
        QCOMPARE(f.pieces.first().from, 40.);
        QVERIFY(f.remove(0) && f.remove(0) && !f.remove(0));   // the last one stays
        QVERIFY(f.trim(0, 0, 500, 100) && f.pieces[0].to == 100);
        QVERIFY(!f.set(0, "speed", std::nan("")) && !f.set(7, "speed", 1) && !f.removeRange(0, 100));
    }
    void whatLiesOnTheFilm() {
        auto f = Film::of("/a.mp4", 100);
        f.titles << Title{"Hello", 50, 60};
        f.patches << Patch{{0.1, 0.2, 0.3, 0.1}, 5, 8};
        QVERIFY(f.removeRange(20, 30));
        QCOMPARE(f.titles[0].from, 40.);                       // it stays on its picture
        QVERIFY(f.removeRange(0, 10));
        QVERIFY(f.patches.isEmpty());                          // its picture has gone
        f.patches << Patch{{0.1, 0.2, 0.3, 0.1}, 0, 5};
        const auto before = f;
        f.rotate(90);
        QVERIFY(std::abs(f.patches[0].where.x() - 0.7) < 1e-9 && std::abs(f.patches[0].where.y() - 0.1) < 1e-9 && f.patches[0].where.width() == 0.1);
        f.rotate(270);
        QVERIFY(std::abs(f.patches[0].where.x() - 0.1) < 1e-9 && f.turn == before.turn);
        f.flip(true);
        QVERIFY(f.mirror && std::abs(f.patches[0].where.x() - 0.6) < 1e-9);
        f.rotate(90);
        QVERIFY(!f.mirror && f.upside);                        // what was left and right is now above and below
        QCOMPARE(Film::fromMap(f.toMap()), f);
        QVERIFY(Film::fromMap({{"pieces", QVariantList{QVariantMap{{"source", ""}, {"from", 9}, {"to", 1}}}}}).pieces.isEmpty());
        QVERIFY(Film::of("/ä;,%.mp4", 3).edl().endsWith(QStringLiteral("%10%/ä;,%.mp4,0.000000,3.000000")));
    }

    void whatFfprobeSays() {
        const QByteArray json = R"({"streams":[{"codec_type":"video","codec_name":"hevc","width":1440,"height":1080,"sample_aspect_ratio":"4:3","avg_frame_rate":"30000/1001","pix_fmt":"yuv420p10le","color_transfer":"smpte2084","side_data_list":[{"rotation":-90}]},
            {"codec_type":"audio","codec_name":"aac","channels":6,"sample_rate":"48000","tags":{"language":"eng"}},{"codec_type":"video","codec_name":"mjpeg","disposition":{"attached_pic":1}},{"codec_type":"subtitle","codec_name":"subrip"}],
            "format":{"duration":"61.5","size":"1000000","bit_rate":"130000","start_time":"0.5","format_long_name":"Matroska"}})";
        const auto f = Facts::parse("/x.mkv", json);
        QVERIFY(f.trouble.isEmpty() && f.wide == 1080 && f.high == 1920 && f.turn == 90 && f.hdr() && f.depth() == 10 && f.length == 61.5);
        QVERIFY(std::abs(f.rate - 29.97) < 0.01 && f.count("video") == 1 && f.first("audio")->channels == 6 && f.first("audio")->language == "eng");
        QVERIFY(!Facts::parse("/x.txt", "").trouble.isEmpty() && !Facts::parse("/x.txt", "{\"streams\":[]}").trouble.isEmpty());
        const auto marks = Facts::joined(Facts::marks("10.5,10.4,K__\n10.6,10.5,_D_\nN/A,3,___\n", 0.5) + Facts::marks("2.5,N/A,K__\n2.6,2.5,___\n2.5,N/A,K__\nrubbish\n", 0.5));
        QVERIFY(marks.size() == 3 && marks[0].pts == 2 && marks[0].key && marks[0].dts < marks[1].dts && marks[0].dts > 1.99 && !marks[1].key && marks[2].pts == 10);
        QVERIFY(Input::of("-x.mp4").last() == "file:-x.mp4");
    }

    void losslessWhenItCan() {
        auto        film = Film::of("/a.mp4", 100);
        Bake::Known known{{"/a.mp4", facts("/a.mp4")}, {"/b.mp4", facts("/b.mp4", 50, 1280, 720)}, {"/c.webm", facts("/c.webm", 50, 1280, 720, "vp9", "opus")}};
        QVERIFY(film.keepRange(20, 40));
        QVERIFY(Bake::whyExact(film, known, "mp4").isEmpty());
        double     moved = 0;
        const auto keyed = Bake::onKeys(film, {{"/a.mp4", {0, 10, 19.2, 22, 30}}}, &moved);
        QVERIFY(keyed.pieces[0].from == 19.2 && std::abs(moved - 0.8) < 1e-9 && keyed.pieces[0].to == 40);
        Wish w;
        w.codec = "copy";
        auto plan = Bake::plan(keyed, known, w);
        QVERIFY2(plan.trouble.isEmpty() && plan.steps.size() == 1, qPrintable(plan.trouble));
        QVERIFY(last(plan).contains("copy") && !last(plan).contains("-filter_complex") && last(plan).last() == "out.mp4");
        film.turn = 90;
        QVERIFY(Bake::whyExact(film, known, "mp4").isEmpty()); // one piece: a mark in the file is enough
        QVERIFY(last(Bake::plan(film, known, w)).contains("-display_rotation:v:0"));
        film.split(10);
        QVERIFY(!Bake::whyExact(film, known, "mp4").isEmpty());
        film.turn = 0;
        plan = Bake::plan(film, known, w);
        QCOMPARE(plan.steps.size(), 4);                        // two pieces, a list of them, and the whole
        QVERIFY(last(plan).contains("concat"));
        film.set(0, "volume", 0.5);
        QVERIFY(!Bake::plan(film, known, w).trouble.isEmpty());
        QVERIFY(Bake::whyExact(Film::of("/c.webm", 50), known, "mp4").contains("OPUS") || Bake::whyExact(Film::of("/c.webm", 50), known, "mp4").isEmpty());
        QVERIFY(!Bake::whyExact(Film::of("/c.webm", 50), known, "mov").isEmpty());
    }
    // Pictures at 25 a second, one in fifty stands by itself, two of three wait for the next: I P B B P B B … `open`: the two
    // before each that stands by itself are read after it and look at both sides.
    static QList<Mark> pictures(double length, bool open = false) {
        QList<Mark> all;
        const int   n = int(length * 25);
        for (int i = 0; i < n; ++i) {
            const int k = i % 50;
            int       shown = k == 0 || k == 49 ? i : k % 3 == 1 ? i + 2 : i - 1;
            if (open && i > 2)                                 // … 48 B B | the next I comes before them
                shown = k == 0 || k == 1 ? (k ? i - 3 : i) : k == 2 ? i - 3 : i;
            all << Mark{shown / 25., (i - 1) / 25., k == 0};
        }
        return all;
    }
    void cutsWithoutEncoding() {
        Bake::Known known{{"/a.mp4", facts("/a.mp4")}, {"/hevc.mp4", facts("/hevc.mp4", 100, 1920, 1080, "hevc")}};
        Bake::Marks marks{{"/a.mp4", pictures(100)}, {"/hevc.mp4", pictures(100)}};
        auto        film = Film::of("/a.mp4", 100);
        film.keepRange(10.71, 60.47);
        auto c = Bake::cuts(film, known, marks, "mp4");
        QVERIFY2(c.why.isEmpty(), qPrintable(c.why));
        QCOMPARE(c.parts.size(), 3);
        // From the picture nearest to the cut to the next that stands by itself; then a copy, as far as nothing looks ahead.
        QVERIFY(!c.parts[0].copy && std::abs(c.parts[0].from - 10.72) < 1e-6 && std::abs(c.parts[0].to - 12) < 1e-6);
        QVERIFY(c.parts[1].copy && c.parts[1].from == 12 && c.parts[1].to < 60.48 && c.parts[1].to > 60.34);
        QVERIFY(!c.parts[2].copy && c.parts[2].from == c.parts[1].to && std::abs(c.parts[2].to - 60.48) < 1e-6);
        QVERIFY(std::abs(c.film.length() - (c.parts[2].to - c.parts[0].from)) < 1e-9 && c.again < 1.5);
        // All that is copied is read before the place where the copy stops, and nothing else.
        for (const auto& m : marks["/a.mp4"])
            if (m.pts >= 12)
                QCOMPARE(m.dts < c.parts[1].stop, m.pts < c.parts[1].to - 1e-6);
        // Exactly at such places, or up to the end, nothing is encoded.
        film = Film::of("/a.mp4", 100);
        film.keepRange(20, 100);
        c = Bake::cuts(film, known, marks, "mp4");
        QVERIFY(c.parts.size() == 1 && c.parts[0].copy && c.parts[0].stop == -1 && c.again == 0);
        // Where pictures look back over the one that stands by itself, a copy cannot begin.
        c = Bake::cuts(film, known, {{"/a.mp4", pictures(100, true)}}, "mp4");
        QVERIFY(!c.why.isEmpty() || c.again > 0);
        // What it cannot do, it says.
        QVERIFY(!Bake::cuts(film, known, {}, "mp4").why.isEmpty() && !Bake::cuts(film, known, marks, "webm").why.isEmpty() && !Bake::cuts({}, known, marks, "mp4").why.isEmpty());
        auto other = film;
        other.set(0, "speed", 2);
        QVERIFY(!Bake::cuts(other, known, marks, "mp4").why.isEmpty());
        other = Film::of("/hevc.mp4", 100);
        other.keepRange(10, 50);
        QVERIFY(!Bake::cuts(other, known, marks, "mp4").why.isEmpty());
        other = Film::of("/a.mp4", 100);
        other.keepRange(12.2, 12.9);                           // between two of them: there is nothing to copy
        QVERIFY(!Bake::cuts(other, known, marks, "mp4").why.isEmpty());

        film = Film::of("/a.mp4", 100);
        film.removeRange(30.3, 50.1);
        const auto two = Bake::cuts(film, known, marks, "mp4");
        Wish       whole;
        const auto plan = Bake::smart(two, known, whole);
        QVERIFY2(plan.trouble.isEmpty() && two.why.isEmpty(), qPrintable(plan.trouble));
        QVERIFY(plan.instead && last(*plan.instead).contains("libx264") && plan.instead->steps.size() == 1);
        double own = 0, copied = 0;
        for (const auto& s : plan.steps)
            if (s.call.arguments.contains("mpegts"))
                (s.call.arguments.contains("libx264") ? own : copied) += s.length;
        QVERIFY(std::abs(own - two.again) < 1e-9 && std::abs(own + copied - two.film.length()) < 1e-9 && copied > 70);
        const auto join = std::find_if(plan.steps.begin(), plan.steps.end(), [](const Step& s) { return s.call.arguments.contains("parts.txt"); });
        QVERIFY(join != plan.steps.end() && graph(join->call.arguments).contains("concat=n=2:v=0:a=1") && join->call.arguments.contains("-video_track_timescale"));
        const auto j = join->call.arguments;
        QCOMPARE(j[j.indexOf("-map") + 1], QStringLiteral("2:v:0")); // the list comes after the two files of the sound
    }
    void aHeadForAllParts() {
        const QByteArray sps("\x67\x64\0\x28\xac", 5), pps("\x68\xee", 2), ownSps("\x67\x64\0\x29\x0e\xac", 6), ownPps("\x68\x0e\xeb", 3), start("\0\0\0\1", 4);
        const auto       all = Bake::parameters(start + sps + start + pps + start.mid(1) + "\x65picture" + start + ownSps + start + ownPps + start + sps);
        QCOMPARE(all, (QList<QByteArray>{sps, pps, ownSps, ownPps}));
        QVERIFY(Bake::parameters({}).isEmpty() && Bake::parameters("nothing").isEmpty());
        const auto head = Bake::head(all);
        QCOMPARE(head.mid(0, 6), QByteArray("\1\x64\0\x29\xff\xe2", 6)); // the higher level speaks for both
        QVERIFY(head.contains(ownSps) && head.contains(ownPps) && head.endsWith(QByteArray("\xfd\xf8\xf8\0", 4)));
        QVERIFY(Bake::head({sps, pps, QByteArray("\x67\x64\0\x28\xad", 5)}).isEmpty()); // the same number, but others
        QVERIFY(Bake::head({sps}).isEmpty() && Bake::head({}).isEmpty());

        const auto box = [](const char* kind, const QByteArray& of) { const auto n = of.size() + 8; return QByteArray{} + '\0' + char(n >> 16) + char(n >> 8) + char(n) + kind + of; };
        const auto film = [&](const QByteArray& avcC, bool last = true) {
            const auto moov = box("moov", box("mvhd", "12345678") + box("trak", box("mdia", box("minf", box("stbl", box("stsd", QByteArray(8, 'x') + box("avc1", QByteArray(78, 'y') + box("avcC", avcC) + box("pasp", "12345678"))) + box("stco", "offsets!"))))) + box("trak", "sound"));
            return box("ftyp", "isom") + (last ? QByteArray() : moov) + box("mdat", "moov avcC pictures") + (last ? moov : QByteArray());
        };
        QTemporaryDir dir;
        const auto    path = dir.filePath("x.mp4");
        const auto    put  = [&](const QByteArray& b) { QFile f(path); return f.open(QIODevice::WriteOnly) && f.write(b) == b.size(); };
        const auto    get  = [&] { QFile f(path); return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray(); };
        QVERIFY(put(film("old")));
        QCOMPARE(Bake::behead(path, head), QString());
        QVERIFY(get() == film(head));                          // every box around it has grown by as much
        QCOMPARE(Bake::behead(path, "tiny"), QString());
        QVERIFY(get() == film("tiny"));
        QVERIFY(put(film("old", false)) && !Bake::behead(path, head).isEmpty() && get() == film("old", false)); // what is elsewhere would have to be moved
        QVERIFY(put("rubbish") && !Bake::behead(path, head).isEmpty() && !Bake::behead(dir.filePath("gone"), head).isEmpty());
    }
    void exactWhenItMust() {
        auto        film = Film::of("/a.mp4", 100);
        Bake::Known known{{"/a.mp4", facts("/a.mp4")}, {"/b.mp4", facts("/b.mp4", 50, 1280, 720)}, {"/mute.mp4", facts("/mute.mp4", 10, 1280, 720, "h264", "")}};
        film.insert(1, {"/b.mp4", 5, 15});
        film.insert(2, {"/mute.mp4", 0, 10});
        film.set(1, "speed", 0.25);
        film.set(0, "fadeIn", 1);
        film.titles << Title{"Hi: 'you'; [x]", 1, 4};
        film.patches << Patch{{0.25, 0.25, 0.5, 0.5}, 2, 3};
        film.rotate(90);
        film.crop = {0, 0, 1, 0.5};
        Wish w;
        w.high = 720;
        const auto plan = Bake::plan(film, known, w);
        QVERIFY2(plan.trouble.isEmpty(), qPrintable(plan.trouble));
        const auto g = graph(last(plan));
        for (const auto* part : {"concat=n=3:v=1:a=1", "setpts=PTS/0.2500", "atempo=0.5,atempo=0.5", "fade=t=in:st=0:d=1.000", "afade=t=in", "anullsrc", "transpose=1", "overlay=", "crop=1080:960:0:0", "force_original_aspect_ratio=decrease"})
            QVERIFY2(g.contains(part), part);
        QVERIFY(!g.contains("Hi:"));                           // the words of a title never stand in a graph
        QCOMPARE(g.count('['), g.count(']'));
        QCOMPARE(Bake::sizeOf(film, known, 720), QSize(810, 720));
        QVERIFY(plan.bytes > 1e5 && plan.seconds > 1);
        // Every name that is used has been made, and is used once.
        static const QRegularExpression mark("\\[([a-z]+\\d*)\\]");
        QHash<QString, int>             count;
        for (auto it = mark.globalMatch(g); it.hasNext();)
            ++count[it.next().captured(1)];
        for (auto it = count.begin(); it != count.end(); ++it)
            QVERIFY2(it.value() == 2 || it.key() == "out" || it.key() == "a", qPrintable(it.key() + QString::number(it.value())));
    }
    void aSizeInMegabytes() {
        const auto  film = Film::of("/a.mp4", 100);
        Bake::Known known{{"/a.mp4", facts("/a.mp4")}};
        Wish        w;
        w.megabytes = 25;
        auto plan = Bake::plan(film, known, w);
        QCOMPARE(plan.steps.size(), 2);                        // it looks at the film first
        QVERIFY(last(plan).contains("-pass") && plan.bytes < 25e6 && plan.videoBits * 100 / 8 < 25e6 && plan.videoBits > 1.5e6);
        w.hardware = true;
        plan = Bake::plan(film, known, w);
        QVERIFY(plan.steps.size() == 1 && last(plan).contains("h264_vaapi"));
        QVERIFY(graph(last(plan)).contains("[0:v:0]scale_vaapi=w=1920:h=1080:format=nv12[out]") && !graph(last(plan)).contains("hwupload")); // it never leaves the graphics processor
        QVERIFY(plan.instead && last(*plan.instead).contains("libx264") && !last(*plan.instead).contains("-hwaccel") && !plan.instead->instead);
        auto turned = film;
        turned.turn = 90;
        const auto other = Bake::plan(turned, known, w);
        QVERIFY(graph(last(other)).contains("hwupload") && last(other).contains("-hwaccel") && !last(other).contains("-hwaccel_output_format"));
        w.render = true;                                       // the desktop has a program for it: it is told what, and nothing about how
        w.high   = 720;
        plan     = Bake::plan(film, known, w);
        QVERIFY(plan.steps.size() == 1 && plan.steps[0].call.program == "dynos-render" && plan.instead && last(*plan.instead).contains("h264_vaapi"));
        QVERIFY(last(plan).join(' ').contains("--size 25.00") && last(plan).join(' ').endsWith("--height 720 /a.mp4 out.mp4") && !last(plan).contains("--"));
        turned.titles << Title{"T", 1, 4};
        plan = Bake::plan(turned, known, w);
        const auto said = last(plan).mid(last(plan).indexOf("--") + 1);
        QVERIFY(last(plan).contains("--length") && said.contains("title-0.png") && said[said.indexOf("-map") + 1] == "[out]" && !said.contains("-c:v") && !said.join(' ').contains("vaapi") && !said.contains("-hwaccel") && said.last() == "out.mp4");
        w.render = false, w.high = 0;
        w.megabytes = 0.1;
        QVERIFY(!Bake::plan(film, known, w).trouble.isEmpty());
        QVERIFY(Bake::bitsFor({1920, 1080}, 24, "h264", 70, false) > 2 * Bake::bitsFor({1280, 720}, 24, "h264", 70, false) * 0.7);
        QVERIFY(Bake::bitsFor({1920, 1080}, 24, "hevc", 70, false) < Bake::bitsFor({1920, 1080}, 24, "h264", 70, false));
        QCOMPARE(Bake::heard("out_time_us=1500000"), 1.5);
        QCOMPARE(Bake::heard("frame=3"), -1.);
        QCOMPARE(Bake::heard("out_time_us=N/A"), -1.);
    }
    void otherKinds() {
        auto        film = Film::of("/a.mp4", 100);
        Bake::Known known{{"/a.mp4", facts("/a.mp4")}, {"/s.mp3", facts("/s.mp3", 60, 0, 0, "", "mp3")}};
        for (const auto& [kind, to, needle] : std::initializer_list<std::tuple<const char*, const char*, const char*>>{{"moving", "gif", "palettegen"}, {"moving", "webp", "libwebp_anim"}, {"moving", "avif", "avif"}, {"frame", "png", "-frames:v"}, {"frames", "jpg", "frames/%05d.jpg"}, {"sound", "mp3", "libmp3lame"}, {"sound", "flac", "flac"}}) {
            Wish w;
            w.kind = kind, w.to = to, w.from = 10, w.to_ = 20;
            const auto plan = Bake::plan(film, known, w);
            QVERIFY2(plan.trouble.isEmpty(), qPrintable(plan.trouble));
            QVERIFY2(last(plan).join(' ').contains(needle), needle);
            QVERIFY(plan.bytes > 0 && plan.seconds > 0 && !plan.how.isEmpty());
        }
        Wish w;
        w.kind = "sheet", w.to = "png", w.across = 3, w.down = 2;
        const auto sheet = Bake::plan(film, known, w);
        QCOMPARE(sheet.steps.size(), 7);
        auto late = Film::of("/s.mp3", 60);                    // it begins with sound alone
        QVERIFY(late.insert(1, {"/a.mp4", 0, 60}));
        const auto mixed = Bake::plan(late, known, w);
        QVERIFY(mixed.trouble.isEmpty());
        QCOMPARE(mixed.steps.size(), 4);
        w.kind = "film";
        QVERIFY(!Bake::plan(Film::of("/s.mp3", 60), known, w).trouble.isEmpty()); // no picture in it
        QVERIFY(!Bake::plan(Film::of("/gone.mp4", 60), known, w).trouble.isEmpty());
        QVERIFY(!Bake::plan({}, known, w).trouble.isEmpty());
        w = {};
        w.words = "soft", w.wordsFrom = "/a.srt";
        QVERIFY(last(Bake::plan(film, known, w)).contains("mov_text"));
        w.words = "burnt";
        QVERIFY(graph(last(Bake::plan(film, known, w))).contains("subtitles=words.srt"));
        w.codec = "copy";
        QVERIFY(!Bake::plan(film, known, w).trouble.isEmpty());
        const auto j = Bake::join({"/r/1.mkv", "/r/2.mkv"}, "mp4", true);
        QVERIFY(last(j).contains("concat") && last(j).contains("copy"));
    }
    void subtitles() {
        auto film = Film::of("/a.mp4", 100);
        film.removeRange(10, 20);
        film.set(1, "speed", 2);
        const auto out = QString::fromUtf8(Bake::words("1\n00:00:05,000 --> 00:00:12,000\nBefore\nthe cut\n\n2\r\n00:00:13,000 --> 00:00:15,000\r\nGone\r\n\r\n3\n00:00:30.500 --> 00:00:32.500\nAfter\n", film, "/a.mp4"));
        QVERIFY2(out.contains("00:00:05,000 --> 00:00:10,000\nBefore\nthe cut\n"), qPrintable(out));
        QVERIFY(!out.contains("Gone"));
        QVERIFY(out.contains("2\n00:00:15,250 --> 00:00:16,250\nAfter\n"));
        QVERIFY(Bake::words("nonsense\n-->\n", film, "/a.mp4").isEmpty());
    }
    void drawing() {
        Title t{"Photon", 0, 1};
        const auto p = Bake::paint(t, {640, 360});
        int        seen = 0, low = 0;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                if (qAlpha(p.pixel(x, y)) > 200)
                    ++seen, low += y > 260;
        QVERIFY(seen > 200 && low > seen * 9 / 10);
        // The shadow is soft: from the letters outwards it takes nearly every step of darkness, not a few bands.
        QSet<int> steps;
        for (int y = 0; y < 360; ++y)
            for (int x = 0; x < 640; ++x)
                if (const auto c = p.pixel(x, y); qAlpha(c) > 0 && qRed(c) == 0)
                    steps << qAlpha(c);
        QVERIFY2(steps.size() > 80, qPrintable(QString::number(steps.size())));
        // Where the strokes of a letter lie over each other there is no hole: as much is covered as when Qt writes the words itself.
        Title  plain{"Queen", 0, 1};
        plain.at = {0.5, 0.5}, plain.size = 0.4, plain.shade = false;
        QImage own(640, 360, QImage::Format_ARGB32_Premultiplied);
        own.fill(Qt::transparent);
        QPainter q(&own);
        QFont    font(QFontDatabase::hasFamily("Inter") ? "Inter" : QFontDatabase::hasFamily("Inter Variable") ? "Inter Variable" : QFont().family());
        font.setPixelSize(144), font.setWeight(QFont::DemiBold), font.setHintingPreference(QFont::PreferNoHinting);
        q.setFont(font), q.setPen(Qt::white), q.drawText(own.rect(), Qt::AlignCenter, plain.text), q.end();
        const auto cover = [](const QImage& i) {
            double sum = 0;
            for (int y = 0; y < i.height(); ++y)
                for (int x = 0; x < i.width(); ++x)
                    sum += qAlpha(i.pixel(x, y)) / 255.;
            return sum;
        };
        const double a = cover(Bake::paint(plain, {640, 360})), b = cover(own);
        QVERIFY2(b > 5000 && std::abs(a / b - 1) < 0.02, qPrintable(QStringLiteral("%1 %2").arg(a).arg(b)));
        t.text = QString(400, 'W');                            // too wide: it is made to fit
        QCOMPARE(qAlpha(Bake::paint(t, {640, 360}).pixel(2, 306)), 0);
        QImage one(480, 270, QImage::Format_RGB32);
        one.fill(Qt::gray);
        const auto sheet = Bake::sheet({one, {}, one}, {1, 2, 3}, 2, "Name", "facts");
        QVERIFY(sheet.width() > 960 && sheet.height() > 540);
        QVERIFY(Bake::sheet({}, {}, 2, "", "").isNull());
    }

    void recordings() {
        Take::Shot s;
        s.kind = "film", s.camera = "/dev/video0", s.microphone = "mic";
        auto a = Take::camera(s, "/t/1.mkv", 3).arguments;
        QVERIFY(a.contains("matroska") && a.contains("/t/1.mkv") && a.contains("-ss") && a.last() == "pipe:1" && !graph(a).contains("hflip"));
        QCOMPARE(Take::camera(s, {}).arguments.count("matroska"), 0); // only looks
        s.mirror = true;
        QVERIFY(graph(Take::camera(s, "/t/1.mkv").arguments).startsWith("[0:v]hflip"));
        s.system = true;
        a = Take::sound(s, "/t/1.mkv").arguments;
        QVERIFY(graph(a).contains("amix") && a.contains("@DEFAULT_MONITOR@") && a.contains("mic"));
        s.kind = "screen", s.what = "region", s.region = {11, 20, 301, 201};
        QCOMPARE(Take::mixing(s).size(), 3);
        a = Take::screen(s, "/t/1.mkv", Take::sourceOf(s), {}).arguments;
        QVERIFY(a.contains("11,20 300x200") && a.contains("--audio=photon_mix.monitor"));
        s.what = "window", s.address = "0x55aa";
        QVERIFY(Take::needsWindowRecorder(s) && Take::mixing(s).isEmpty());
        auto fast = s;
        fast.what = "region", fast.pointer = true, fast.hardware = true;
        a = Take::screen(fast, "/t/1.mkv", {}, {}).arguments;
        QVERIFY(a.contains("h264_vaapi") && a.contains("-d") && a.join(' ').contains("scale_vaapi=format=nv12:out_range=limited") && !a.contains("-x")); // no picture passes through the processor
        QVERIFY(a.contains("low_power=0"));
        fast.frugal = true;
        QVERIFY(Take::screen(fast, "/t/1.mkv", {}, {}).arguments.contains("low_power=1"));
        QCOMPARE(Take::screen(s, "/t/1.mkv", {}, "/x.sh").arguments, (QStringList{"/x.sh", "window:55aa", "/t/1.mkv", "default_output|default_input", "yes"}));
        bool peak = false;
        QVERIFY(Take::level("lavfi.astats.Overall.Peak_level=-12.5", &peak) == -12.5 && peak);
        QVERIFY(Take::level("lavfi.astats.Overall.RMS_level=-inf", &peak) == -120 && !peak);
        QCOMPARE(Take::level("frame:1", &peak), -999.);
        const auto list = Take::sounds(R"([{"name":"alsa_in","description":"Built-in Microphone"},{"name":"alsa_out.monitor","description":"Monitor"}])");
        QVERIFY(list.size() == 1 && list[0].name == "Built-in Microphone" && Take::sounds("no json").isEmpty());
        QTemporaryDir d;
        for (const auto& [n, index, name] : std::initializer_list<std::tuple<const char*, const char*, const char*>>{{"video0", "0", "FaceTime HD Camera: FaceTime HD"}, {"video1", "1", "FaceTime HD Camera"}, {"video10", "0", "USB"}}) {
            QDir(d.path()).mkpath(n);
            QFile i(d.path() + '/' + n + "/index"), t(d.path() + '/' + n + "/name");
            QVERIFY(i.open(QIODevice::WriteOnly) && t.open(QIODevice::WriteOnly));
            i.write(index), t.write(name);
        }
        const auto cameras = Take::cameras(d.path());
        QVERIFY(cameras.size() == 2 && cameras[0].name == "FaceTime HD Camera" && cameras[1].id == "/dev/video10");
    }

    void whereOneStopped() {
        QCOMPARE(Memory::resumeAt(5, 3600), 0.);
        QCOMPARE(Memory::resumeAt(3550, 3600), 0.);            // the names at the end
        QCOMPARE(Memory::resumeAt(600, 3600), 600.);
        QCOMPARE(Memory::resumeAt(50, 90), 0.);                // a short one is seen again
        QTemporaryDir d;
        const auto    film = d.path() + "/a.mp4";
        QVERIFY(QFile(film).open(QIODevice::WriteOnly));
        {
            Memory m(d.path() + "/m.json");
            m.keep(film, {{"at", 600.}, {"length", 3600.}});
            m.keep("/gone.mp4", {{"at", 1.}});
            m.keep(film, {{"aid", 2}});
            QVERIFY(m.save());
        }
        Memory m(d.path() + "/m.json");
        QCOMPARE(m.of(film)["at"].toDouble(), 600.);
        QCOMPARE(m.recent().size(), 1);                        // what is not there is not offered
        QCOMPARE(m.recent()[0].toMap()["title"].toString(), QStringLiteral("a"));
        m.forget(film);
        QVERIFY(m.recent().isEmpty());
        QFile bad(d.path() + "/bad.json");
        QVERIFY(bad.open(QIODevice::WriteOnly) && bad.write("{\"a\":[[[") > 0);
        bad.close();
        QVERIFY(Memory(bad.fileName()).recent().isEmpty());
        for (int i = 0; i < Memory::MOST + 20; ++i)
            m.keep(QStringLiteral("/%1").arg(i), {});
        QVERIFY(m.of("/0").isEmpty());
    }

    void programs() {
        Tool    t;
        QString trouble = "none";
        QList<QByteArray> lines;
        connect(&t, &Tool::done, this, [&](const QString& s) { trouble = s; });
        connect(&t, &Tool::line, this, [&](const QByteArray& l) { lines << l; });
        t.start({"sh", {"-c", "echo one; echo two >&2; printf three"}, {}});
        QTRY_COMPARE(trouble, QString());
        QVERIFY(lines.contains("one") && lines.contains("two") && lines.contains("three"));
        t.start({"sh", {"-c", "echo bad thing >&2; exit 3"}, {}});
        QTRY_COMPARE(trouble, QStringLiteral("bad thing"));
        t.start({"no-such-program-at-all", {}, {}});
        QTRY_COMPARE(trouble, QStringLiteral("no-such-program-at-all is not installed."));
        t.start({"sh", {"-c", "sleep 60 & sleep 60"}, {}});
        QTRY_VERIFY(t.running());
        QTest::qWait(100);
        t.stop();
        QTRY_COMPARE(trouble, QStringLiteral("Stopped."));
        t.start({"sh", {"-c", "trap 'exit 0' INT; echo listening; while :; do sleep 0.05; done"}, {}});
        QTRY_VERIFY(lines.contains("listening"));              // a busy computer needs its time until then
        trouble = "none";
        t.finish();
        QTRY_COMPARE(trouble, QString());
        QVERIFY(!t.forced());
        QByteArray data;
        connect(&t, &Tool::data, this, [&](const QByteArray& b) { data += b; });
        trouble = "none";
        t.start({"sh", {"-c", "printf 'a\\nb'"}, {}, true});
        QTRY_COMPARE(trouble, QString());
        QCOMPARE(data, QByteArray("a\nb"));
    }
};

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");                   // titles are drawn, but there need not be a screen
    QGuiApplication app(argc, argv);
    CoreTest        test;
    return QTest::qExec(&test, argc, argv);
}
#include "core_test.moc"
