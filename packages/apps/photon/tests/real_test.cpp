// With the real ffmpeg, ffprobe and mpv: is a film that was cut or encoded really what it should be? Its pictures are
// counted and compared with those of the source, its sound is laid beside the old one, its colours are asked for. Where these
// programs are missing it says so and is skipped (77). It also tells how long things take: lines that begin with NUMBER.
#include "Bake.hpp"
#include "Loudness.hpp"
#include "Places.hpp"
#include "Player.hpp"
#include "Cutter.hpp"
#include "Queue.hpp"
#include "Stills.hpp"
#ifdef HAVE_MPV
#include "Mpv.hpp"
#endif
#include <QElapsedTimer>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <cmath>
#include <cstring>

class RealTest : public QObject {
    Q_OBJECT
    QTemporaryDir home;
    QString       at(const QString& name) const { return home.filePath(name); }

    static QByteArray run(const QString& program, const QStringList& args, bool errors = false) {
        QProcess p;
        p.start(program, args);
        p.closeWriteChannel();
        if (!p.waitForFinished(240000) || p.exitCode() != 0)
            qWarning().noquote() << program << args.join(' ') << "\n" << p.readAllStandardError().right(2000);
        return errors ? p.readAllStandardError() : p.readAllStandardOutput();
    }
    static QByteArray ffmpeg(const QStringList& args) { return run("ffmpeg", QStringList{"-nostdin", "-v", "error", "-y"} + args); }
    static Facts      facts(const QString& path) { return Facts::parse(path, run("ffprobe", Facts::call(path).arguments)); }

    // A film that never looks the same twice: moving test pattern with grain, and noise as sound, whose place can be found.
    QString film(const QString& name, double length, const QString& size = "1280x720", const QStringList& how = {}, const QString& rate = "30000/1001") {
        const auto path = at(name);
        ffmpeg(QStringList{"-f", "lavfi", "-i", QStringLiteral("testsrc2=s=%1:r=%2:d=%3,noise=alls=10:allf=t").arg(size, rate).arg(length), "-f", "lavfi", "-i", QStringLiteral("anoisesrc=d=%1:c=pink:r=48000:a=0.4:seed=7").arg(length)}
            + (how.isEmpty() ? QStringList{"-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-g", "90", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv"} : how)
            + QStringList{"-c:a", "aac", "-b:a", "192k", "-ac", "2", path});
        return path;
    }
    struct Shown { double at; QByteArray sum; };
    static QList<Shown> pictures(const QString& path, double from = -1, double length = -1) { // decoded, one after the other
        const auto   all = ffmpeg(QStringList{"-noautorotate"} + (from >= 0 ? QStringList{"-ss", QString::number(from, 'f', 6), "-t", QString::number(length, 'f', 6)} : QStringList()) + QStringList{"-i", path, "-map", "0:v:0", "-fps_mode", "passthrough", "-enc_time_base", "demux", "-f", "framemd5", "-"});
        QList<Shown> list;
        double       tick = 1;
        for (const auto& line : all.split('\n')) {
            if (line.startsWith("#tb 0:")) {
                const auto parts = line.mid(6).trimmed().split('/');
                tick             = parts.value(0).toDouble() / parts.value(1).toDouble();
            }
            const auto f = line.split(',');
            if (!line.startsWith('#') && f.size() >= 6)
                list << Shown{f[2].trimmed().toDouble() * tick, f[5].trimmed()};
        }
        return list;
    }
    static std::vector<float> sound(const QString& path, double from = 0, double length = 1e4) { // on its own clock: a gap is silence
        const auto         raw = ffmpeg({"-ss", QString::number(from, 'f', 6), "-t", QString::number(length, 'f', 6), "-i", path, "-map", "0:a:0", "-af", "aresample=48000:async=1:first_pts=0", "-ac", "1", "-f", "f32le", "-"});
        std::vector<float> all(size_t(raw.size()) / 4);
        std::memcpy(all.data(), raw.constData(), all.size() * 4);
        return all;
    }
    // By how many ms `a` comes later than `b` around a time: where the two are most alike.
    static double later(const std::vector<float>& a, const std::vector<float>& b, double at) {
        const int from = int(at * 48000), n = 6000, reach = 2400;
        double    best = -1e9;
        int       lag  = 9999;
        if (from < reach || size_t(from + n + reach) > std::min(a.size(), b.size()))
            return 9999;
        for (int d = -reach; d <= reach; ++d) {
            double sum = 0, own = 1e-9;
            for (int i = 0; i < n; ++i) {
                const double x = double(a[size_t(from + d + i)]);
                sum += x * double(b[size_t(from + i)]), own += x * x;
            }
            if (sum / std::sqrt(own) > best)
                best = sum / std::sqrt(own), lag = d;
        }
        return lag / 48.;
    }
    static double measured(const QString& what, const QString& a, const QString& b, double from, double length, const QString& same = "null") { // ssim or psnr
        const auto said = run("ffmpeg", {"-nostdin", "-i", a, "-ss", QString::number(from, 'f', 6), "-t", QString::number(length, 'f', 6), "-i", b, "-filter_complex", QStringLiteral("[0:v]setpts=N/25/TB[x];[1:v]%1,setpts=N/25/TB[y];[x][y]%2").arg(same, what), "-f", "null", "-"}, true);
        static const QRegularExpression ssim("All:([\\d.]+)"), psnr("average:([\\d.]+|inf)");
        const auto m = (what == "ssim" ? ssim : psnr).match(QString::fromUtf8(said));
        return m.captured(1) == "inf" ? 99 : m.captured(1).toDouble();
    }
    // Through the queue, as the app does it. `instead` is taken away: here nothing may be hidden by the slower way.
    double make(Plan plan, const QString& target, QString* wrong) {
        Queue q;
        plan.instead.reset();
        bool          over = false;
        QElapsedTimer clock;
        clock.start();
        q.put(plan, target, "film", {}, [&](const QString& trouble) { *wrong = trouble, over = true; });
        if (!QTest::qWaitFor([&] { return over; }, 240000))
            *wrong = "It never ended.";
        return double(clock.elapsed()) / 1000;
    }
    static Bake::Marks marks(const Film& film, const Bake::Known& known) {
        Bake::Marks all;
        for (const auto& p : film.pieces)
            for (const double t : {p.from, p.to})
                all[p.source] = Facts::joined(all[p.source] + Facts::marks(run("ffprobe", Facts::marksNear(p.source, t, known[p.source].begin).arguments), known[p.source].begin));
        return all;
    }

    // Cuts a film without encoding it, and looks at every picture of what comes out.
    void cut(const Film& film, const QString& target, double least = 0.985) {
        Bake::Known known;
        for (const auto& p : film.pieces)
            known[p.source] = facts(p.source);
        const auto source = film.pieces.first().source;
        const auto c      = Bake::cuts(film, known, marks(film, known), QFileInfo(target).suffix());
        QVERIFY2(c.why.isEmpty(), qPrintable(c.why));
        QString wrong;
        const auto took = make(Bake::smart(c, known, Wish{}), target, &wrong);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        const auto is = pictures(target);
        QList<Shown> was;
        double       begin = 0;
        for (const auto& p : c.film.pieces) {
            for (auto s : pictures(p.source, p.from - c.still, p.to - p.from))
                was << Shown{s.at - c.still + begin, s.sum};
            begin += p.length();
        }
        QCOMPARE(is.size(), was.size());                       // not one too many, not one too few
        int same = 0, late = 0, copied = 0;
        for (qsizetype i = 0; i < is.size(); ++i) {
            same += is[i].sum == was[i].sum;
            late += std::abs(is[i].at - was[i].at) > 0.0021;   // Matroska counts in milliseconds
        }
        QCOMPARE(late, 0);
        double t = 0;
        for (const auto& p : c.parts) {                        // what was copied is the same to the last bit: an SSIM of 1
            for (qsizetype i = 0; p.copy && i < is.size(); ++i)
                if (was[i].at > t - 0.001 && was[i].at < t + p.to - p.from - 0.004) {
                    ++copied;
                    QVERIFY2(is[i].sum == was[i].sum, qPrintable(QStringLiteral("picture %1 at %2 s").arg(i).arg(was[i].at)));
                }
            t += p.to - p.from;
        }
        QVERIFY(copied > 0 && same >= copied);
        if (film.pieces.size() == 1) {
            const auto ssim = measured("ssim", target, source, c.film.pieces[0].from - c.still, c.film.length());
            QVERIFY2(ssim > least, qPrintable(QString::number(ssim)));
        }
        // The sound: as long, and at its place, at the beginning, around the cuts and at the end.
        const auto now = sound(target);
        begin          = 0;
        for (const auto& p : c.film.pieces) {
            const auto old = sound(p.source, p.from, p.to - p.from);
            std::vector<float> part(now.begin() + std::min<qsizetype>(qsizetype(now.size()), qsizetype(begin * 48000)), now.end());
            for (const double where : {0.2, p.length() / 2, p.length() - 0.5})
                if (const double off = later(part, old, where); off != 9999)
                    QVERIFY2(std::abs(off) < 10, qPrintable(QStringLiteral("%1 ms at %2 s").arg(off).arg(begin + where)));
            begin += p.length();
        }
        QVERIFY2(std::abs(double(now.size()) / 48000 - film.length()) < 0.06, qPrintable(QString::number(double(now.size()) / 48000)));
        const auto f = facts(target), of = known[source];
        QVERIFY(f.range == of.range && f.matrix == of.matrix && f.primaries == of.primaries && f.transfer == of.transfer && f.pixel == of.pixel && f.turn == of.turn && f.wide == of.wide && f.high == of.high);
        qInfo().noquote() << QStringLiteral("NUMBER cut to %1 s, %2 of %3 pictures identical, %4 s encoded again: %5 s").arg(c.film.length(), 0, 'f', 2).arg(same).arg(is.size()).arg(c.again, 0, 'f', 2).arg(took, 0, 'f', 2);
    }

  private slots:
    void initTestCase() {
        Places::root = home.path();
        for (const auto* name : {"HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_STATE_HOME", "XDG_DATA_HOME"})
            qputenv(name, home.path().toUtf8());
        QVERIFY(QFileInfo(film("a.mp4", 20)).size() > 100000);
    }

    void trimmed() { auto f = Film::of(at("a.mp4"), facts(at("a.mp4")).length); f.keepRange(3.37, 15.81); cut(f, at("trimmed.mp4")); }
    void fromTheStart() { auto f = Film::of(at("a.mp4"), facts(at("a.mp4")).length); f.keepRange(0, 7.77); cut(f, at("start.mp4")); }
    void toTheEnd() { auto f = Film::of(at("a.mp4"), facts(at("a.mp4")).length); f.keepRange(4.2, facts(at("a.mp4")).length); cut(f, at("end.mov")); }
    void withoutTheMiddle() { auto f = Film::of(at("a.mp4"), facts(at("a.mp4")).length); f.removeRange(6.61, 11.13); cut(f, at("middle.mp4")); }
    void inOtherOrder() { auto f = Film::of(at("a.mp4"), facts(at("a.mp4")).length); f.split(9.4); f.move(1, 0); cut(f, at("order.mkv")); }
    void inMatroska() {
        ffmpeg({"-i", at("a.mp4"), "-c", "copy", at("a.mkv")});
        auto f = Film::of(at("a.mkv"), facts(at("a.mkv")).length);
        f.keepRange(3.37, 15.81);
        cut(f, at("trimmed.mkv"));
    }
    void turned() {                                            // as a telephone writes it
        ffmpeg({"-display_rotation:v:0", "90", "-i", at("a.mp4"), "-c", "copy", at("turned.mp4")});
        QVERIFY(facts(at("turned.mp4")).turn != 0);
        auto f = Film::of(at("turned.mp4"), facts(at("turned.mp4")).length);
        f.keepRange(5.05, 14);
        cut(f, at("turned cut.mp4"));
    }
    void inFullRange() {
        film("full.mp4", 12, "1280x720", {"-vf", "scale=out_range=pc,format=yuvj420p", "-color_range", "pc", "-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-g", "75"}, "25");
        QCOMPARE(facts(at("full.mp4")).range, QStringLiteral("pc"));
        auto f = Film::of(at("full.mp4"), facts(at("full.mp4")).length);
        f.keepRange(1.5, 10.3);
        cut(f, at("full cut.mp4"));
    }
    // Pictures that look over the one that stands by itself: the cut finds another place, or says that it cannot.
    void openGroups() {
        film("open.mp4", 14, "1280x720", {"-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-x264-params", "open-gop=1:keyint=50:bframes=3", "-pix_fmt", "yuv420p"}, "25");
        auto f = Film::of(at("open.mp4"), facts(at("open.mp4")).length);
        f.keepRange(3.3, 11.7);
        Bake::Known known{{at("open.mp4"), facts(at("open.mp4"))}};
        const auto  c = Bake::cuts(f, known, marks(f, known), "mp4");
        if (!c.why.isEmpty())
            return;
        const auto plan = Bake::smart(c, known, Wish{});
        Queue      q;                                          // with the slower way, as in the app: what comes out is right in any case
        bool       over = false;
        QString    wrong;
        q.put(plan, at("open cut.mp4"), "film", {}, [&](const QString& t) { wrong = t, over = true; });
        QVERIFY(QTest::qWaitFor([&] { return over; }, 120000));
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        QCOMPARE(pictures(at("open cut.mp4")).size(), pictures(at("open.mp4"), c.film.pieces[0].from - c.still, c.film.length()).size());
        QVERIFY(measured("ssim", at("open cut.mp4"), at("open.mp4"), c.film.pieces[0].from - c.still, c.film.length()) > 0.95);
    }

    void encoded_data() {
        QTest::addColumn<QString>("source"), QTest::addColumn<QString>("codec"), QTest::addColumn<double>("least");
        QTest::newRow("H.264") << "a.mp4" << "h264" << 0.93;
        QTest::newRow("HEVC") << "a.mp4" << "hevc" << 0.92;
        QTest::newRow("full range") << "full.mp4" << "h264" << 0.93;
    }
    void encoded() {                                           // all of it, exactly cut
        QFETCH(QString, source);
        QFETCH(QString, codec);
        QFETCH(double, least);
        const auto  path = at(source);
        Bake::Known known{{path, facts(path)}};
        auto        f = Film::of(path, known[path].length);
        const double gap = 1 / known[path].rate, from = std::round(2.5 / gap) * gap, to = std::round(9 / gap) * gap;
        f.keepRange(from, to);
        Wish w;
        w.codec = codec, w.quality = 85;
        QString    wrong;
        const auto target = at("encoded " + codec + ".mp4");
        const auto took   = make(Bake::plan(f, known, w), target, &wrong);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        const auto is = pictures(target), was = pictures(path, from - gap / 4, to - from);
        QCOMPARE(is.size(), was.size());
        const auto ssim = measured("ssim", target, path, from - gap / 4, to - from), psnr = measured("psnr", target, path, from - gap / 4, to - from);
        QVERIFY2(ssim > least && psnr > 32, qPrintable(QStringLiteral("SSIM %1, PSNR %2").arg(ssim).arg(psnr))); // another range would cost much more
        const auto now = sound(target), old = sound(path, from, to - from);
        for (const double where : {0.3, 3., 6.})
            QVERIFY2(std::abs(later(now, old, where)) < 10, qPrintable(QString::number(later(now, old, where))));
        const auto a = facts(target), b = known[path];
        QVERIFY2(a.range == b.range && a.matrix == b.matrix, qPrintable(a.range + ' ' + b.range + ' ' + a.matrix + ' ' + b.matrix));
        qInfo().noquote() << QStringLiteral("NUMBER encoded %1 s of 720p as %2: %3 s, SSIM %4, PSNR %5, %6 MB").arg(to - from, 0, 'f', 1).arg(codec).arg(took, 0, 'f', 2).arg(ssim, 0, 'f', 4).arg(psnr, 0, 'f', 1).arg(double(QFileInfo(target).size()) / 1e6, 0, 'f', 2);
    }
    void withEverything() {                                    // two speeds, a turn, a crop, a title, a blur, a fade: the graph is one that ffmpeg takes
        const auto  path = at("a.mp4");
        Bake::Known known{{path, facts(path)}};
        auto        f = Film::of(path, known[path].length);
        f.keepRange(2, 12), f.split(5);
        f.set(1, "speed", 2), f.set(0, "fadeIn", 1), f.set(1, "volume", 0.5);
        f.titles << Title{"It's: [a] \"title\"; %1", 1, 3};
        f.patches << Patch{{0.25, 0.25, 0.3, 0.3}, 0.5, 2};
        f.rotate(90);
        f.crop = {0, 0, 1, 0.5};
        QString wrong;
        make(Bake::plan(f, known, Wish{}), at("everything.mp4"), &wrong);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        const auto a = facts(at("everything.mp4"));
        QVERIFY(a.wide == 720 && a.high == 640 && std::abs(a.length - f.length()) < 0.1);
        QCOMPARE(pictures(at("everything.mp4")).size(), qRound(f.length() * a.rate));
    }
    void otherKinds() {
        const auto  path = at("a.mp4");
        Bake::Known known{{path, facts(path)}};
        const auto  film = Film::of(path, known[path].length);
        for (const auto& [kind, to] : std::initializer_list<std::pair<const char*, const char*>>{{"moving", "gif"}, {"moving", "webp"}, {"moving", "avif"}, {"frame", "png"}, {"frame", "jpg"}, {"sheet", "png"}, {"sound", "m4a"}, {"sound", "mp3"}, {"sound", "flac"}, {"sound", "opus"}, {"sound", "wav"}, {"film", "webm"}}) {
            Wish w;
            w.kind = kind, w.to = to, w.from = 4, w.to_ = QLatin1String(kind) == "frame" ? 4 : 6, w.high = 240, w.rate = QLatin1String(kind) == "moving" ? 10 : 0, w.across = 2, w.down = 2;
            if (w.to == "webm")
                w.codec = "vp9";
            QString    wrong;
            const auto target = at(QStringLiteral("other %1.%2").arg(kind, to));
            make(Bake::plan(film, known, w), target, &wrong);
            QVERIFY2(wrong.isEmpty() && QFileInfo(target).size() > 0, qPrintable(target + ": " + wrong));
        }
        Wish w;                                                // a size that it must keep to
        w.megabytes = 2;
        QString wrong;
        make(Bake::plan(film, known, w), at("small.mp4"), &wrong);
        QVERIFY2(wrong.isEmpty() && QFileInfo(at("small.mp4")).size() < 2'000'000 && QFileInfo(at("small.mp4")).size() > 1'200'000, qPrintable(wrong + QString::number(QFileInfo(at("small.mp4")).size())));
    }
    void subtitles() {
        QFile srt(at("a.srt"));
        QVERIFY(srt.open(QIODevice::WriteOnly) && srt.write("1\n00:00:05,000 --> 00:00:07,000\nHello\n") > 0);
        srt.close();
        const auto  path = at("a.mp4");
        Bake::Known known{{path, facts(path)}};
        auto        f = Film::of(path, known[path].length);
        f.keepRange(4, 9);
        for (const auto* how : {"soft", "burnt"}) {
            Wish w;
            w.words = how, w.wordsFrom = at("a.srt");
            QString wrong;
            make(Bake::plan(f, known, w), at(QStringLiteral("%1.mp4").arg(how)), &wrong);
            QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
            QCOMPARE(facts(at(QStringLiteral("%1.mp4").arg(how))).count("subtitle"), QLatin1String(how) == "soft" ? 1 : 0);
        }
        QVERIFY(run("ffmpeg", {"-nostdin", "-v", "error", "-i", at("soft.mp4"), "-map", "0:s:0", "-f", "srt", "-"}).contains("00:00:01,000 --> 00:00:03,000"));
    }
    void withTheGraphicsProcessor() {
        Queue q;
        q.check();
        QVERIFY(QTest::qWaitFor([&] { return q.checked() && !q.hardware().isEmpty(); }, 15000) || true);
        if (!q.hardware().contains("h264"))
            QSKIP("There is no graphics processor that encodes.");
        const auto  path = at("a.mp4");
        Bake::Known known{{path, facts(path)}};
        for (const int turn : {0, 90}) {
            auto f = Film::of(path, known[path].length);
            f.turn = turn;
            Wish w;
            w.hardware = true, w.quality = 80;
            QString    wrong;
            const auto took = make(Bake::plan(f, known, w), at("card.mp4"), &wrong);
            QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
            QCOMPARE(pictures(at("card.mp4")).size(), pictures(path).size());
            const auto ssim = measured("ssim", at("card.mp4"), path, 0, 100, turn ? "transpose=1" : "null");
            QVERIFY2(ssim > 0.93, qPrintable(QString::number(ssim)));
            qInfo().noquote() << QStringLiteral("NUMBER encoded 20 s of 720p with the graphics processor%1: %2 s, SSIM %3").arg(turn ? " after turning" : "").arg(took, 0, 'f', 2).arg(ssim, 0, 'f', 4);
        }
    }
    void howLongItTakes() {                                    // a minute of 1080p, saved after one cut
        const auto  path = film("long.mp4", 60, "1920x1080", {"-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency", "-crf", "24", "-g", "250", "-profile:v", "high", "-pix_fmt", "yuv420p"}, "30");
        Bake::Known known{{path, facts(path)}};
        auto        f = Film::of(path, known[path].length);
        f.keepRange(10.1, 55.3);
        const auto c = Bake::cuts(f, known, marks(f, known), "mp4");
        QVERIFY2(c.why.isEmpty(), qPrintable(c.why));
        QString    wrong;
        const auto quick = make(Bake::smart(c, known, Wish{}), at("quick.mp4"), &wrong);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        Wish w;
        w.quality       = 85;
        const auto slow = make(Bake::plan(f, known, w), at("slow.mp4"), &wrong);
        QVERIFY2(wrong.isEmpty(), qPrintable(wrong));
        qInfo().noquote() << QStringLiteral("NUMBER 45 s of 1080p30, %1 processors: saved by copying in %2 s, by encoding in %3 s").arg(QThread::idealThreadCount()).arg(quick, 0, 'f', 1).arg(slow, 0, 'f', 1);
        QVERIFY(quick < slow);
    }

    void stillsAndLoudness() {
        Fetcher f;
        QImage  got;
        QElapsedTimer clock;
        clock.start();
        f.want(at("a.mp4"), 7, 90, false, [&](const QImage& p) { got = p; });
        QTRY_VERIFY_WITH_TIMEOUT(!got.isNull(), 15000);
        QCOMPARE(got.size(), QSize(160, 90));
        qInfo().noquote() << QStringLiteral("NUMBER a still of 720p: %1 ms").arg(clock.elapsed());
        QRectF seen(9, 9, 9, 9);
        ffmpeg({"-i", at("a.mp4"), "-t", "8", "-vf", "pad=iw:ih+160:0:80:black", "-c:v", "libx264", "-preset", "ultrafast", at("bars.mp4")});
        f.bars(at("bars.mp4"), 8, 0, [&](const QRectF& r) { seen = r; });
        QTRY_VERIFY_WITH_TIMEOUT(seen.x() < 9, 20000);
        QVERIFY2(std::abs(seen.y() - 80. / 880) < 0.01 && std::abs(seen.height() - 720. / 880) < 0.02, qPrintable(QStringLiteral("%1 %2").arg(seen.y()).arg(seen.height())));
        // 997 Hz at −23 dBFS in both channels is −23 LUFS (EBU Tech 3341).
        ffmpeg({"-f", "lavfi", "-i", "aevalsrc=0.070795*sin(2*PI*997*t)|0.070795*sin(2*PI*997*t):s=48000:d=20", at("tone.wav")});
        Loudness   l;
        QSignalSpy done(&l, &Loudness::measured);
        clock.restart();
        l.setPath(at("tone.wav"));
        QTRY_COMPARE_WITH_TIMEOUT(done.size(), 1, 20000);
        QVERIFY2(std::abs(l.curve().loudness + 23) < 0.15, qPrintable(QString::number(l.curve().loudness)));
        qInfo().noquote() << QStringLiteral("NUMBER loudness of 20 s: %1 ms").arg(clock.elapsed());
    }

    void plays() {
#ifndef HAVE_MPV
        QSKIP("There is no libmpv.");
#else
        std::shared_ptr<Engine::Canvas> canvas;
        Engine::maker = [&](QObject* parent) -> Engine* {
            auto* e = new Mpv(parent);
            e->set("ao", "null");
            canvas = e->canvas(false);                         // drawn into memory, as where there is no OpenGL
            return e;
        };
        {
            Player p;
            QVERIFY(canvas);
            p.ready(true);
            p.load({at("a.mp4")});
            QTRY_VERIFY_WITH_TIMEOUT(p.open(), 15000);
            QTRY_VERIFY(std::abs(p.length() - 20) < 0.1);
            QTRY_VERIFY(p.film() && p.natural() == QSize(1280, 720));
            QTRY_VERIFY_WITH_TIMEOUT(p.at() > 0.3, 15000);     // it runs
            p.play(false), p.go(5);
            QTRY_VERIFY(std::abs(p.at() - 5) < 0.05);
            QTest::qWait(300);
            const auto seen = canvas->paint(QSize(640, 360));
            QVERIFY(seen.pixelColor(320, 180) != QColor(Qt::black) || seen.pixelColor(100, 100) != QColor(Qt::black));
            const auto still = p.still();
            QCOMPARE(still.size(), QSize(1280, 720));
            p.step(1);
            QTRY_VERIFY(p.at() > 5.02 && p.at() < 5.08);
            // An edited film plays as one, although nothing was written.
            QTRY_VERIFY(!p.cutter()->facts().isEmpty());
            QVERIFY(p.cutter()->removeRange(6, 12));
            QTRY_VERIFY_WITH_TIMEOUT(p.open() && std::abs(p.length() - 14) < 0.1, 15000);
            p.go(10);
            QTRY_VERIFY(std::abs(p.at() - 10) < 0.05);
            // And what cannot be played says so.
            QFile bad(at("bad.mp4"));
            QVERIFY(bad.open(QIODevice::WriteOnly) && bad.write(QByteArray(5000, 'x')) > 0);
            bad.close();
            p.load({at("bad.mp4")});
            QTRY_VERIFY_WITH_TIMEOUT(!p.trouble().isEmpty(), 15000);
        }
        canvas.reset();
#endif
    }
};

int main(int argc, char** argv) {
    for (const auto* name : {"ffmpeg", "ffprobe"})
        if (QStandardPaths::findExecutable(name).isEmpty())
            return printf("%s is not installed: nothing was tested\n", name), 77;
    qputenv("QT_QPA_PLATFORM", "offscreen");
    qputenv("QTEST_FUNCTION_TIMEOUT", "600000");
    QGuiApplication app(argc, argv);
    std::setlocale(LC_NUMERIC, "C");
    RealTest test;
    return QTest::qExec(&test, argc, argv);
}
#include "real_test.moc"
