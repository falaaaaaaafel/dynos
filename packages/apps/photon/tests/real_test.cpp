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
#include <QScopeGuard>
#include <QSignalSpy>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QTest>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>
#include <vector>

namespace {
    // A piece of a source. A cut lies half a picture before the picture it means, so a piece from the start begins below 0:
    // there is nothing there, and what follows is later by as much.
    struct Part {
        double      from = 0, length = -1;                     // without a length: all of it
        double      start() const { return std::max(0., from); }
        double      late() const { return start() - from; }
        QStringList args() const { return length < 0 ? QStringList() : QStringList{"-ss", QString::number(start(), 'f', 6), "-t", QString::number(length - late(), 'f', 6)}; }
    };
    struct Shown { double at; QByteArray sum; };
}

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
            + (how.isEmpty() ? QStringList{"-c:v", "libx264", "-preset", "veryfast", "-crf", "20", "-g", "90", "-sc_threshold", "0", "-pix_fmt", "yuv420p", "-colorspace", "bt709", "-color_primaries", "bt709", "-color_trc", "bt709", "-color_range", "tv"} : how)
            + QStringList{"-c:a", "aac", "-b:a", "192k", "-ac", "2", path});
        return path;
    }
    QString minute() {                                           // 1080p with few pictures that stand by themselves
        return QFile::exists(at("long.mp4")) ? at("long.mp4") : film("long.mp4", 60, "1920x1080", {"-c:v", "libx264", "-preset", "ultrafast", "-tune", "zerolatency", "-crf", "24", "-g", "250", "-profile:v", "high", "-pix_fmt", "yuv420p"}, "30");
    }
    static QList<Shown> pictures(const QString& path, const Part& piece = {}) { // decoded, one after the other
        const auto   all = ffmpeg(QStringList{"-noautorotate"} + piece.args() + QStringList{"-i", path, "-map", "0:v:0", "-fps_mode", "passthrough", "-enc_time_base", "demux", "-f", "framemd5", "-"});
        QList<Shown> list;
        double       tick = 1;
        for (const auto& line : all.split('\n')) {
            if (line.startsWith("#tb 0:")) {
                const auto parts = line.mid(6).trimmed().split('/');
                tick             = parts.value(0).toDouble() / parts.value(1).toDouble();
            }
            const auto f = line.split(',');
            if (!line.startsWith('#') && f.size() >= 6)
                list << Shown{f[2].trimmed().toDouble() * tick + piece.late(), f[5].trimmed()};
        }
        return list;
    }
    static QImage picture(const QString& path, double when, const QString& scale = {}) { // the first one from `when` on
        return QImage::fromData(ffmpeg({"-ss", QString::number(std::max(0., when), 'f', 6), "-i", path, "-map", "0:v:0", "-frames:v", "1", "-vf", scale + "format=bgr24", "-c:v", "bmp", "-f", "image2pipe", "-"}), "BMP").convertToFormat(QImage::Format_RGB32);
    }
    static double unlike(const QImage& a, const QImage& given) { // steps of 255 per pixel and colour
        const auto b = given.convertToFormat(QImage::Format_RGB32), c = a.convertToFormat(QImage::Format_RGB32);
        if (a.isNull() || a.size() != given.size())
            return 999;
        double sum = 0;
        for (int y = 0; y < b.height(); ++y)
            for (int x = 0; x < b.width(); ++x) {
                const auto p = b.pixel(x, y), q = c.pixel(x, y);
                sum += std::abs(qRed(p) - qRed(q)) + std::abs(qGreen(p) - qGreen(q)) + std::abs(qBlue(p) - qBlue(q));
            }
        return sum / 3 / b.width() / b.height();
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
    static double measured(const QString& what, const QString& a, const QString& b, const Part& piece, const QString& same = "null") { // ssim or psnr
        const auto said = run("ffmpeg", QStringList{"-nostdin", "-i", a} + piece.args() + QStringList{"-i", b, "-filter_complex", QStringLiteral("[0:v]setpts=N/25/TB[x];[1:v]%1,setpts=N/25/TB[y];[x][y]%2").arg(same, what), "-f", "null", "-"}, true);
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
            for (auto s : pictures(p.source, {p.from - c.still, p.to - p.from}))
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
            const auto ssim = measured("ssim", target, source, {c.film.pieces[0].from - c.still, c.film.length()});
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
        QCOMPARE(pictures(at("open cut.mp4")).size(), pictures(at("open.mp4"), {c.film.pieces[0].from - c.still, c.film.length()}).size());
        QVERIFY(measured("ssim", at("open cut.mp4"), at("open.mp4"), {c.film.pieces[0].from - c.still, c.film.length()}) > 0.95);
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
        const auto is = pictures(target), was = pictures(path, {from - gap / 4, to - from});
        QCOMPARE(is.size(), was.size());
        const auto ssim = measured("ssim", target, path, {from - gap / 4, to - from}), psnr = measured("psnr", target, path, {from - gap / 4, to - from});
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
            const auto ssim = measured("ssim", at("card.mp4"), path, {0, 100}, turn ? "transpose=1" : "null");
            QVERIFY2(ssim > 0.93, qPrintable(QString::number(ssim)));
            qInfo().noquote() << QStringLiteral("NUMBER encoded 20 s of 720p with the graphics processor%1: %2 s, SSIM %3").arg(turn ? " after turning" : "").arg(took, 0, 'f', 2).arg(ssim, 0, 'f', 4);
        }
    }
    void howLongItTakes() {                                    // a minute of 1080p, saved after one cut
        const auto  path = minute();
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
        // Of 7 s it is the picture that stands by itself before (every 90 pictures: at 6.006 s), and behind the last of these
        // (18.018 s) there is one too.
        const double group = 90 * 1001 / 30000.;
        const auto   key   = [&](int i) { return picture(at("a.mp4"), i * group - 0.01, "scale=160:90:flags=fast_bilinear,"); };
        QVERIFY2(unlike(got, key(2)) < 1 && unlike(got, key(3)) > 3, qPrintable(QStringLiteral("%1 %2").arg(unlike(got, key(2))).arg(unlike(got, key(3)))));
        got = {};
        f.want(at("a.mp4"), 19.8, 90, false, [&](const QImage& p) { got = p; });
        QTRY_VERIFY_WITH_TIMEOUT(!got.isNull(), 15000);
        QVERIFY2(unlike(got, key(6)) < 1, qPrintable(QString::number(unlike(got, key(6)))));
        const auto lengthy = minute();
        int        came    = 0;                                // a strip of them, as below the film
        clock.restart();
        for (int i = 0; i < 24; ++i)
            f.want(lengthy, 60 * (i + 0.5) / 24, 64, false, [&](const QImage& p) { came += !p.isNull(); });
        QTRY_COMPARE_WITH_TIMEOUT(came, 24, 60000);
        qInfo().noquote() << QStringLiteral("NUMBER a strip of 24 stills of 1080p: %1 ms").arg(clock.elapsed());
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

#define NONE_REFUSED(where) if (const auto no = refused(where); !no.isEmpty()) QFAIL(qPrintable(no))
    void takesEveryWord() {                                    // every name and value that Photon tells mpv is one that it knows
#ifndef HAVE_MPV
        QSKIP("There is no libmpv.");
#else
        Mpv*                            engine = nullptr;
        std::shared_ptr<Engine::Canvas> canvas;
        Engine::maker = [&](QObject* parent) -> Engine* {
            engine = new Mpv(parent);
            engine->set("ao", "null");
            canvas = engine->canvas(false);
            connect(engine, &Engine::redraw, engine, [&] { if (canvas) canvas->paint(QSize(320, 180)); }, Qt::QueuedConnection);
            return engine;
        };
        {
            Player p;
            QVERIFY(canvas);
            const auto refused = [&](const QString& where) {   // all answers are in when the last question has one
                QTest::qWait(250);
                QStringList no, log;
                for (const auto& r : std::exchange(engine->refusals, {}))
                    (r.startsWith("log ") ? log : no) << r;
                if (!log.isEmpty())
                    qInfo().noquote() << where << "- mpv says:" << log.join(" | ");
                return no.isEmpty() ? QString() : where + ": " + no.join(" | ");
            };
            p.ready(true);
            NONE_REFUSED("start");
            p.load({at("a.mp4")});
            QTRY_VERIFY_WITH_TIMEOUT(p.open() && p.at() > 0.3, 15000);
            NONE_REFUSED("open");
            const QHash<QString, QVariantList> picture{{"brightness", {0.3, -1., 0.}}, {"contrast", {0.3, 0.}}, {"saturation", {-1., 0.}}, {"gamma", {0.2, 0.}}, {"hue", {-0.4, 0.}}, {"sharp", {1., -1., 0.}},
                {"deinterlace", {"yes", "no", "auto"}}, {"aspect", {"16:9", "4:3", "2.39:1", "1:1", "9:16", ""}}, {"scaling", {"sharp", "exact", "fast"}}, {"tone", {"bt.2390", "hable", "mobius", "spline", "clip", "auto"}},
                {"smooth", {true, false}}, {"fill", {true, false}}, {"bars", {QVariant(QVariantList{0., 0.1, 1., 0.8}), QVariant(QVariantList{})}}};
            for (auto it = picture.begin(); it != picture.end(); ++it)
                for (const auto& v : it.value())
                    p.setPicture(it.key(), v);
            NONE_REFUSED("picture");
            const QHash<QString, QVariantList> lettering{{"size", {1.5, 1.}}, {"place", {0., 1.}}, {"colour", {"#ffd60a", "#ffffff"}}, {"back", {"outline", "box", "shadow"}}, {"delay", {0.5, 0.}}, {"delay2", {-0.5, 0.}},
                {"shown", {false, true}}, {"own", {true, false}}};
            for (auto it = lettering.begin(); it != lettering.end(); ++it)
                for (const auto& v : it.value())
                    p.setLettering(it.key(), v);
            NONE_REFUSED("lettering");
            for (const auto* preset : {"voice", "bass"}) {     // the second one changes only the numbers of the filters that run
                p.setSound("preset", preset);
                QTest::qWait(300);
                NONE_REFUSED(QStringLiteral("preset %1").arg(preset));
            }
            for (const auto* mix : {"mono", "left", "right", "swap", "voices", ""})
                p.setSound("mix", mix), QTest::qWait(150);
            p.setSound("night", true), QTest::qWait(150);
            p.setSound("even", true), p.setSound("level", 4.), QTest::qWait(150);
            p.setSound("level", -3.), p.setSound("delay", 0.1), p.setVolume(1.6), QTest::qWait(300);
            p.setVolume(1.9), QTest::qWait(150);
            p.setVolume(0.5), p.setMuted(true), p.setMuted(false);
            NONE_REFUSED("sound");
            p.setSpeed(1.5), p.shuttle(-1), QTest::qWait(300), p.shuttle(0), p.setSpeed(1);
            p.mark("a", 2), p.mark("b", 4), QTest::qWait(100), p.mark("");
            p.setLoop("one"), p.setLoop("");
            p.useVoice(0), p.useVoice(1), p.useWord(0), p.useWord2(0);
            NONE_REFUSED("playing");
            p.play(false), p.frame(1), QTest::qWait(300), p.frame(-1), QTest::qWait(300);
            NONE_REFUSED("one picture");
            QTRY_VERIFY(!p.cutter()->facts().isEmpty());
            p.cutter()->rotate(90), p.cutter()->flip(true), QTest::qWait(200), p.cutter()->undo(), p.cutter()->undo();
            QVERIFY(p.cutter()->removeRange(6, 12));
            QTest::qWait(1000);
            NONE_REFUSED("cut");
            p.close();
            NONE_REFUSED("close");
        }
        canvas.reset();
#endif
    }
    void plays() {
#ifndef HAVE_MPV
        QSKIP("There is no libmpv.");
#else
        std::shared_ptr<Engine::Canvas> canvas;
        Engine*                         engine = nullptr;
        double                          to = -1, landed = -1, first = 0; // where it shall go; when its picture was there
        double                          known = -1;            // the length, as it is known when a film says that it is open
        QElapsedTimer                   clock;
        QList<double>                   drawn;                 // how long each picture took
        Engine::maker = [&](QObject* parent) -> Engine* {
            engine = new Mpv(parent);
            engine->set("ao", "null");
            canvas = engine->canvas(false);                    // drawn into memory, as where there is no OpenGL
            connect(engine, &Engine::opened, engine, [&] { known = engine->get("duration").toDouble(); });
            connect(engine, &Engine::redraw, engine, [&] {
                QElapsedTimer one;
                one.start();
                if (canvas)
                    canvas->paint(QSize(640, 360)), drawn << double(one.nsecsElapsed()) / 1e6;
            }, Qt::QueuedConnection);
            connect(engine, &Engine::changed, engine, [&](const QString& name, const QVariant& v) {
                // It says at once where it goes, and then the time of the picture that it has found, which is never quite the same here.
                if (name == "time-pos" && v.isValid() && landed < 0 && std::abs(v.toDouble() - to) > 0.003)
                    first = v.toDouble(), landed = double(clock.nsecsElapsed()) / 1e6;
            });
            return engine;
        };
        const auto lost = [&](Player& p) {                     // what there is beside the film and what mpv had to say, if something of it is missing
            QStringList is;
            for (const auto& v : p.voices() + p.words())
                is << QStringLiteral("%1 %2 external %3 on %4").arg(v.toMap()["id"].toInt()).arg(v.toMap()["name"].toString()).arg(v.toMap()["external"].toBool()).arg(v.toMap()["on"].toBool());
            return "there are: " + is.join("; ") + "\n  " + static_cast<Mpv*>(engine)->refusals.join("\n  ");
        };
        Mpv::tells = "v";
        const auto quiet = qScopeGuard([] { Mpv::tells = "error"; });
        const auto aim  = [&](double where) { to = where, landed = -1, clock.start(); };
        const auto seek = [&](double where, const char* how) { // ms until the picture of that time is there
            QTest::qWait(60);
            aim(where);
            engine->command({"seek", where, how});
            return QTest::qWaitFor([&] { return landed >= 0; }, 20000) ? landed : -1.;
        };
        // Goes to 24 places far from each other, exactly and roughly. `rate` and `group` tell where the pictures are.
        const auto seeks = [&](const QString& name, int count, double rate, int group) {
            for (const bool exact : {true, false}) {
                QList<double> took;
                for (int i = 0; i < 24; ++i) {
                    const int    frame = (i * 197 + 41) % (count - 2) + 1;
                    const double is = (exact ? frame : frame / group * group) / rate;
                    took << seek((frame - (exact ? 0.5 : 0.4)) / rate, exact ? "absolute+exact" : "absolute+keyframes");
                    if (!exact && frame % group == 0)
                        continue;                              // just before that one: the group before it may be meant
                    QVERIFY2(took.last() >= 0 && std::abs(first - is) < 0.002, qPrintable(QStringLiteral("picture %1: at %2 instead of %3").arg(frame).arg(first).arg(is)));
                }
                std::sort(took.begin(), took.end());
                qInfo().noquote() << QStringLiteral("NUMBER %1, %2 seek: half within %3 ms, the slowest %4 ms").arg(name, exact ? "exact" : "rough").arg(took[12], 0, 'f', 0).arg(took.last(), 0, 'f', 0);
            }
        };
        // The picture on show is number `frame` of the source: more like it than like its neighbours.
        const auto shows = [&](Player& p, const QString& source, int frame, double rate) {
            const auto still = p.still();
            const auto far   = [&](int i) { return unlike(still, picture(source, (i - 0.5) / rate)); };
            const double is = far(frame), before = far(frame - 1), after = far(frame + 1);
            if (is < before && is < after && is < 8)
                return QString();
            return QStringLiteral("picture %1: %2 from it, %3 and %4 from its neighbours").arg(frame).arg(is).arg(before).arg(after);
        };
        {
            const double rate = 30000 / 1001.;
            QFile        own(at("a.srt"));                     // mpv finds it beside a.mp4 itself
            QVERIFY(own.open(QIODevice::WriteOnly) && own.write("1\n00:00:00,200 --> 00:00:00,900\nOwn\n") > 0);
            own.close();
            Player       p;
            QVERIFY(canvas);
            p.ready(true);
            p.load({at("a.mp4")});
            QTRY_VERIFY_WITH_TIMEOUT(p.open(), 15000);
            QTRY_VERIFY(std::abs(p.length() - 20) < 0.1);
            QTRY_VERIFY(p.film() && p.natural() == QSize(1280, 720));
            QTRY_VERIFY_WITH_TIMEOUT(p.at() > 0.3, 15000);     // it runs
            p.play(false);
            QTest::qWait(300);
            aim(5), p.go(5);
            QTRY_VERIFY_WITH_TIMEOUT(landed >= 0, 15000);
            QVERIFY2(std::abs(p.at() - 150 / rate) < 0.002, qPrintable(QString::number(p.at(), 'f', 4)));
            const auto seen = canvas->paint(QSize(640, 360));
            QVERIFY(seen.pixelColor(320, 180) != QColor(Qt::black) || seen.pixelColor(100, 100) != QColor(Qt::black));
            QCOMPARE(p.still().size(), QSize(1280, 720));
            QCOMPARE(shows(p, at("a.mp4"), 150, rate), QString());
            p.frame(1);                                        // one picture on, and one back
            QTRY_VERIFY2_WITH_TIMEOUT(std::abs(p.at() - 151 / rate) < 0.002, qPrintable(QString::number(p.at(), 'f', 4)), 15000);
            QCOMPARE(shows(p, at("a.mp4"), 151, rate), QString());
            p.frame(-1);
            QTRY_VERIFY2_WITH_TIMEOUT(std::abs(p.at() - 150 / rate) < 0.002, qPrintable(QString::number(p.at(), 'f', 4)), 15000);
            seeks("720p, key pictures 3 s apart", 600, rate, 90);
            // An edited film plays as one, although nothing was written.
            QTRY_VERIFY(!p.cutter()->facts().isEmpty());
            QVERIFY(p.cutter()->removeRange(6, 12));
            p.go(10);                                          // at once: the engine is still opening it
            QCOMPARE(p.at(), 10.);
            QTRY_VERIFY2_WITH_TIMEOUT(p.at() - 10 > 0.003 && p.at() - 10 < 1 / rate && std::abs(p.length() - 14) < 0.1, qPrintable(QStringLiteral("%1 of %2").arg(p.at()).arg(p.length())), 15000);
            QCOMPARE(shows(p, at("a.mp4"), 480, rate), QString()); // 16 s of the source
            // With music and subtitles of their own it is cut once more: both are there still, and the words come when they are said.
            QFile srt(at("said.srt"));
            QVERIFY(srt.open(QIODevice::WriteOnly) && srt.write("1\n00:00:15,000 --> 00:00:18,000\nHello\n") > 0);
            srt.close();
            p.addWords(srt.fileName());
            p.cutter()->replaceSound(at("tone.wav"));
            const auto beside = [&](const QVariantList& all) { return !all.isEmpty() && all.last().toMap()["external"].toBool() && all.last().toMap()["on"].toBool(); };
            QTRY_VERIFY2_WITH_TIMEOUT(beside(p.words()) && beside(p.voices()), qPrintable(lost(p)), 15000);
            static_cast<Mpv*>(engine)->refusals.clear();
            QVERIFY(p.cutter()->removeRange(1, 3));
            p.go(8);                                           // 16 s of the source
            QTRY_VERIFY2_WITH_TIMEOUT(p.at() - 8 > 0.003 && p.at() - 8 < 1 / rate && std::abs(p.length() - 12) < 0.1, qPrintable(QStringLiteral("%1 of %2").arg(p.at()).arg(p.length())), 15000);
            QTRY_VERIFY2_WITH_TIMEOUT(beside(p.words()) && beside(p.voices()), qPrintable(lost(p)), 15000);
            QVERIFY2(std::abs(known - 12) < 0.1, qPrintable(QString::number(known)));
            QCOMPARE(p.words().size(), 2);
            QCOMPARE(p.words().last().toMap()["file"].toString(), srt.fileName());
            engine->watch({"sub-text"});
            QTRY_COMPARE_WITH_TIMEOUT(engine->get("sub-text").toString(), QStringLiteral("Hello"), 15000);
            QCOMPARE(shows(p, at("a.mp4"), 480, rate), QString());
            QVERIFY2(p.open() && p.trouble().isEmpty(), qPrintable(p.trouble()));
            {                                                  // again and again, while the computer has much else to do
                std::atomic<bool>        enough = false;
                std::vector<std::thread> others;
                for (unsigned i = 0; i < 2 * std::max(2u, std::thread::hardware_concurrency()); ++i)
                    others.emplace_back([&] { while (!enough) {} });
                const auto end = qScopeGuard([&] { enough = true; for (auto& t : others) t.join(); });
                for (int i = 0; i < 16; ++i) {
                    static_cast<Mpv*>(engine)->refusals.clear();
                    i % 2 ? p.cutter()->redo() : p.cutter()->undo();
                    p.go(4 + i % 5);
                    QTest::qWait(i * 37 % 300);
                    QTRY_VERIFY2_WITH_TIMEOUT(p.words().size() == 2 && p.voices().size() == 2 && beside(p.words()) && beside(p.voices()), qPrintable(QStringLiteral("round %1, ").arg(i) + lost(p)), 15000);
                }
            }
            // The film with few pictures that stand by themselves, and how evenly it runs.
            p.load({minute()});
            QTRY_VERIFY_WITH_TIMEOUT(p.open() && std::abs(p.length() - 60) < 0.1 && p.natural() == QSize(1920, 1080), 15000);
            QVERIFY2(std::abs(known - 60) < 0.1, qPrintable(QString::number(known)));
            p.play(false);
            QTest::qWait(500);                                 // the last times of the running film have come in
            seeks("1080p, key pictures 8 s apart", 1800, 30, 250);
            p.go(1);
            QTest::qWait(1000);
            const auto   lost = [&] { return engine->get("frame-drop-count").toInt() + engine->get("decoder-frame-drop-count").toInt(); };
            const int    before = lost();
            const double begun  = p.at();
            drawn.clear();
            p.play(true);
            QTest::qWait(8000);
            const double ran = p.at() - begun;
            p.play(false);
            std::sort(drawn.begin(), drawn.end());
            QVERIFY(drawn.size() > 100);
            qInfo().noquote() << QStringLiteral("NUMBER 8 s of 1080p30, drawn by the processor: %1 s played, %2 of 240 pictures dropped, one takes %3 ms (95 of 100: %4 ms)").arg(ran, 0, 'f', 2).arg(lost() - before).arg(drawn[drawn.size() / 2], 0, 'f', 1).arg(drawn[drawn.size() * 95 / 100], 0, 'f', 1);
            QVERIFY2(ran > 6 && ran < 8.5, qPrintable(QString::number(ran)));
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
