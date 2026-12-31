#include "Bake.hpp"
#include "Media.hpp"

#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>
#include <vector>

namespace {
    const QStringList QUIET{"-nostdin", "-v", "error", "-y", "-progress", "pipe:1", "-stats_period", "0.4", "-nostats"};
    const QString     CARD = "/dev/dri/renderD128";

    const QStringList OPEN{"-init_hw_device", "vaapi=card:" + CARD, "-filter_hw_device", "card"}, DECODE{"-hwaccel", "vaapi", "-hwaccel_device", "card"};

    // What graphics of the eighth generation decode.
    bool decodes(const Facts& f) {
        const auto* v = f.first("video");
        return v && f.pixel.contains("420") && ((v->codec == "h264" && f.depth() == 8) || ((v->codec == "hevc" || v->codec == "vp9") && f.depth() <= 10) || v->codec == "mpeg2video");
    }
    QString n(double v, int digits = 6) { return QString::number(v, 'f', digits); }
    int     even(double v) { return std::max(2, int(std::lround(v / 2)) * 2); }

    // Which ending can hold which data.
    bool holds(const QString& to, const QString& kind, const QString& codec) {
        static const QHash<QString, QStringList> video{{"mp4", {"h264", "hevc", "av1", "mpeg4", "vp9"}}, {"mov", {"h264", "hevc", "mpeg4", "prores", "mjpeg", "dnxhd"}}, {"webm", {"vp8", "vp9", "av1"}}};
        static const QHash<QString, QStringList> audio{{"mp4", {"aac", "mp3", "ac3", "eac3", "alac", "opus", "flac"}}, {"mov", {"aac", "mp3", "ac3", "alac", "pcm_s16le", "pcm_s24le", "pcm_s16be", "pcm_f32le"}}, {"webm", {"opus", "vorbis"}},
            {"m4a", {"aac", "alac"}}, {"mp3", {"mp3"}}, {"flac", {"flac"}}, {"wav", {"pcm_s16le", "pcm_s24le", "pcm_f32le"}}, {"opus", {"opus"}}, {"ogg", {"vorbis", "opus", "flac"}}};
        if (to == "mkv" || to == "mka")
            return true;
        return (kind == "video" ? video : audio).value(to).contains(codec);
    }
    double crf(const QString& codec, int quality, bool hardware) {
        const double q = std::clamp(quality, 1, 100);
        return codec == "hevc" ? (hardware ? 40 - 0.2 * q : 39 - 0.2 * q) : codec == "vp9" ? 50 - 0.28 * q : codec == "av1" ? 52 - 0.3 * q : hardware ? 38 - 0.2 * q : 36 - 0.21 * q;
    }
    QString tempo(double speed) {                              // one filter goes down to a half only
        QStringList all;
        for (; speed < 0.5; speed *= 2)
            all << "atempo=0.5";
        return (all << "atempo=" + n(speed)).join(',');
    }
    QStringList soundAs(const QString& to, int quality, int channels, double bits) {
        const int k = bits > 0 ? int(bits / 1000) : int(std::lround((96 + 1.6 * quality) * std::max(1, channels) / 2. / 8)) * 8;
        if (to == "mp3")
            return {"-c:a", "libmp3lame", "-b:a", QString::number(std::min(320, k)) + "k"};
        if (to == "flac")
            return {"-c:a", "flac"};
        if (to == "wav")
            return {"-c:a", "pcm_s16le"};
        if (to == "opus" || to == "webm" || to == "ogg")
            return {"-c:a", "libopus", "-b:a", QString::number(std::max(32, k * 3 / 4)) + "k"};
        return {"-c:a", "aac", "-b:a", QString::number(std::max(64, k)) + "k"};
    }
    QStringList faststart(const QString& to) { return to == "mp4" || to == "mov" || to == "m4a" ? QStringList{"-movflags", "+faststart"} : QStringList(); }
}

Wish Wish::fromMap(const QVariantMap& m) {
    Wish       w;
    const auto text = [&](const char* k, QString& v) { if (m.contains(k)) v = m[k].toString(); };
    text("kind", w.kind), text("to", w.to), text("codec", w.codec), text("words", w.words), text("wordsFrom", w.wordsFrom);
    w.high      = std::clamp(m.value("high", 0).toInt(), 0, 4320);
    w.rate      = std::clamp(m.value("rate", 0).toDouble(), 0., 240.);
    w.quality   = std::clamp(m.value("quality", 70).toInt(), 1, 100);
    w.megabytes = std::max(0., m.value("megabytes", 0).toDouble());
    w.sound     = m.value("sound", true).toBool();
    w.voice     = std::max(0, m.value("voice", 0).toInt());
    w.from      = m.value("from", 0).toDouble();
    w.to_       = m.value("until", 0).toDouble();
    w.every     = std::clamp(m.value("every", 1).toDouble(), 0.01, 3600.);
    w.across    = std::clamp(m.value("across", 4).toInt(), 1, 12);
    w.down      = std::clamp(m.value("down", 5).toInt(), 1, 20);
    w.hardware  = m.value("hardware", false).toBool();
    return w;
}

QString Bake::container(const QString& path) {
    const auto end = QFileInfo(path).suffix().toLower();
    if (end == "m4v" || end == "3gp" || end == "f4v")
        return "mp4";
    return QStringList{"mp4", "mov", "mkv", "webm", "m4a", "mp3", "flac", "wav", "opus", "ogg", "mka"}.contains(end) ? end : Media::isSound(path) ? QStringLiteral("mka") : QStringLiteral("mkv");
}

QString Bake::whyExact(const Film& film, const Known& known, const QString& to) {
    if (film.pieces.isEmpty())
        return "There is nothing in it.";
    if (film.mirror || film.upside || film.cropped())
        return "the picture is mirrored or cropped";
    if (!film.titles.isEmpty() || !film.patches.isEmpty())
        return "something is drawn on the picture";
    if (film.turn && (film.pieces.size() > 1 || to == "webm"))
        return "the picture is turned";
    for (const auto& p : film.pieces) {
        if (!p.plain())
            return p.speed != 1 ? "a part has another speed" : p.fadeIn > 0 || p.fadeOut > 0 ? "a part is faded" : "a part has another volume";
        if (p.source != film.pieces.first().source)
            return "it is made of several files";
    }
    const auto f = known.value(film.pieces.first().source);
    if (const auto* v = f.first("video"); v && !holds(to, "video", v->codec))
        return QStringLiteral("%1 does not hold %2").arg(to.toUpper(), v->codec.toUpper());
    if (const auto* a = f.first("audio"); a && !film.silent && film.sound.isEmpty() && !holds(to, "audio", a->codec))
        return QStringLiteral("%1 does not hold %2").arg(to.toUpper(), a->codec.toUpper());
    return {};
}

Film Bake::onKeys(const Film& film, const QHash<QString, QList<double>>& keys, double* moved) {
    Film   f = film;
    double most = 0;
    for (auto& p : f.pieces) {
        const auto all = keys.value(p.source);
        if (p.from < 0.001 || all.isEmpty())
            continue;
        double best = p.from, least = 1e9;
        for (const double k : all)
            if (k < p.to - Film::LEAST && std::abs(k - p.from) < least)
                best = std::max(0., k), least = std::abs(k - p.from);
        if (least < 1e9)
            most = std::max(most, least), p.from = best;
    }
    if (moved)
        *moved = most;
    return f;
}

QSize Bake::sizeOf(const Film& film, const Known& known, int high) {
    if (film.pieces.isEmpty())
        return {};
    const auto f = known.value(film.pieces.first().source);
    double     w = f.wide, h = f.high;
    if (film.turn % 180)
        std::swap(w, h);
    w *= film.crop.width(), h *= film.crop.height();
    if (w < 1 || h < 1)
        return {};
    const double scale = high > 0 ? std::min(1., high / std::min(w, h)) : 1; // it is never made larger
    return {even(w * scale), even(h * scale)};
}

double Bake::cost(const QString& codec, bool hardware) {       // measured on the like of an i5-8257U; Queue corrects it with what it sees
    if (hardware)
        return codec == "hevc" ? 2.4e8 : 3.8e8;
    return codec == "hevc" ? 2.2e7 : codec == "vp9" ? 1.4e7 : codec == "av1" ? 2.8e7 : 8.5e7;
}
double Bake::bitsFor(const QSize& size, double rate, const QString& codec, int quality, bool hardware) {
    // 0.07 bits for a pixel of 1080p24 in H.264 at CRF 21; six steps more are half of it. Small pictures need more for a
    // pixel, and pictures that follow quickly are more alike.
    const double pixels = double(size.width()) * size.height(), better = codec == "hevc" ? 0.62 : codec == "vp9" ? 0.66 : codec == "av1" ? 0.5 : 1;
    const double ground = codec == "hevc" ? 25 : codec == "vp9" ? 30 : codec == "av1" ? 31 : 21;
    const double from   = crf(codec, quality, hardware) - (hardware ? codec == "hevc" ? 1 : 3 : 0);
    return 0.07 * pixels * 24 * std::pow(std::max(rate, 1.) / 24, 0.7) * std::pow(1920. * 1080 / std::max(pixels, 1.), 0.25) * better * std::pow(2, (ground - from) / 6) * (hardware ? 1.3 : 1);
}

Call Bake::tryHardware(const QString& codec, bool frugal) {
    return {"ffmpeg", QStringList{"-nostdin", "-v", "error", "-vaapi_device", CARD, "-f", "lavfi", "-i", "color=black:s=320x240:r=25:d=0.2", "-vf", "format=nv12,hwupload", "-c:v", codec + "_vaapi"} + (frugal ? QStringList{"-low_power", "1"} : QStringList{}) + QStringList{"-f", "null", "-"}, {}};
}

double Bake::heard(const QByteArray& line) {
    if (!line.startsWith("out_time_us=") && !line.startsWith("out_time_ms=")) // both are microseconds, by an old mistake
        return -1;
    bool         ok = false;
    const double t  = line.mid(12).toDouble(&ok) / 1e6;
    return ok ? std::max(0., t) : -1;
}

// ---- subtitles --------------------------------------------------------------------------------------------------------------

QByteArray Bake::words(const QByteArray& srt, const Film& film, const QString& source) {
    static const QRegularExpression times("(\\d+):(\\d\\d):(\\d\\d)[,.](\\d{1,3})\\s*-->\\s*(\\d+):(\\d\\d):(\\d\\d)[,.](\\d{1,3})[^\\n]*\\n");
    const auto text = QString::fromUtf8(srt).replace("\r\n", "\n");
    const auto at   = [](const QRegularExpressionMatch& m, int i) { return m.captured(i).toInt() * 3600 + m.captured(i + 1).toInt() * 60 + m.captured(i + 2).toInt() + m.captured(i + 3).leftJustified(3, u'0').toInt() / 1000.; };
    const auto form = [](double t) { const qint64 ms = std::llround(t * 1000); return QStringLiteral("%1:%2:%3,%4").arg(ms / 3600000, 2, 10, QChar(u'0')).arg(ms / 60000 % 60, 2, 10, QChar(u'0')).arg(ms / 1000 % 60, 2, 10, QChar(u'0')).arg(ms % 1000, 3, 10, QChar(u'0')); };
    struct Line { double from, to; QString text; };
    QList<Line> all;
    auto        it = times.globalMatch(text);
    while (it.hasNext()) {
        const auto m    = it.next();
        const auto next = it.hasNext() ? it.peekNext().capturedStart() : text.size();
        auto       said = text.mid(m.capturedEnd(), next - m.capturedEnd());
        said.replace(QRegularExpression("\\n\\s*\\n[\\s\\S]*$"), ""); // up to the empty line: then comes the next number
        const double a = at(m, 1), b = at(m, 5);
        for (int i = 0; i < film.pieces.size(); ++i)           // said twice if the piece is there twice
            if (const auto& p = film.pieces[i]; p.source == source && a < p.to && b > p.from)
                all << Line{film.where({i, std::max(a, p.from)}), film.where({i, std::min(b, p.to)}), said.trimmed()};
    }
    std::stable_sort(all.begin(), all.end(), [](const Line& x, const Line& y) { return x.from < y.from; });
    QByteArray out;
    int        count = 0;
    for (const auto& l : std::as_const(all))
        if (l.to - l.from > 0.05 && !l.text.isEmpty())
            out += QStringLiteral("%1\n%2 --> %3\n%4\n\n").arg(QString::number(++count), form(l.from), form(l.to), l.text).toUtf8();
    return out;
}

// ---- drawing ---------------------------------------------------------------------------------------------------------------

// Blurs as light through frosted glass: three passes of a box of width √(4σ² + 1) come within 3 % of exp(−x²/2σ²), whatever σ is.
static void soften(QImage& mask, double sigma) {
    const int          reach = int(std::lround((std::sqrt(4 * sigma * sigma + 1) - 1) / 2)), wide = mask.width(), high = mask.height();
    std::vector<uchar> line(size_t(std::max(wide, high)));
    const auto         pass = [&](uchar* first, qsizetype step, int count) {
        for (int i = 0; i < count; ++i)
            line[size_t(i)] = first[i * step];
        int sum = 0;
        for (int i = 0; i < std::min(reach, count); ++i)
            sum += line[size_t(i)];
        for (int i = 0; i < count; ++i) {
            sum += (i + reach < count ? line[size_t(i + reach)] : 0) - (i - reach - 1 >= 0 ? line[size_t(i - reach - 1)] : 0);
            first[i * step] = uchar((sum + reach) / (2 * reach + 1));
        }
    };
    for (int i = 0; reach > 0 && i < 3; ++i) {
        for (int y = 0; y < high; ++y)
            pass(mask.scanLine(y), 1, wide);
        for (int x = 0; x < wide; ++x)
            pass(mask.bits() + x, mask.bytesPerLine(), high);
    }
}

QImage Bake::paint(const Title& title, const QSize& size) {
    QImage out(size.expandedTo({2, 2}), QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    QFont font;
    for (const auto* name : {"Inter", "Inter Variable"})
        if (QFontDatabase::hasFamily(name)) {
            font.setFamily(name);
            break;
        }
    const double high = std::max(6., title.size * out.height());
    font.setPixelSize(std::max(6, int(std::lround(high))));
    font.setWeight(QFont::DemiBold);
    font.setHintingPreference(QFont::PreferNoHinting);
    const QFontMetricsF m(font);
    const auto          lines = title.text.trimmed().split('\n').mid(0, 12);
    double              wide  = 0;
    for (const auto& l : lines)
        wide = std::max(wide, m.horizontalAdvance(l));
    const double fit = wide > out.width() * 0.94 ? out.width() * 0.94 / wide : 1, step = m.height() * 1.05, tall = step * double(lines.size());
    QPainterPath path;
    path.setFillRule(Qt::WindingFill);                         // strokes of a letter may lie over each other
    for (qsizetype i = 0; i < lines.size(); ++i)
        path.addText(-m.horizontalAdvance(lines[i]) / 2, -tall / 2 + step * double(i) + m.ascent(), font, lines[i]);
    // It stays inside the picture, wherever it is put.
    const double w = wide * fit / 2, h = tall * fit / 2;
    const auto   within = [](double v, double room, double all) { return 2 * room >= all ? all / 2 : std::clamp(v, room, all - room); };
    QPainter     p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    p.translate(within(title.at.x() * out.width(), w, out.width()), within(title.at.y() * out.height(), h, out.height()));
    p.scale(fit, fit);
    if (title.shade) {                                         // only as large as the words and what the blur adds to them
        const double sigma = 0.09 * high * fit;
        const auto   all   = p.transform();
        const QRect  room  = all.mapRect(path.boundingRect().translated(0, high * 0.03)).toAlignedRect().adjusted(-int(3 * sigma) - 2, -int(3 * sigma) - 2, int(3 * sigma) + 2, int(3 * sigma) + 2) & out.rect();
        if (!room.isEmpty()) {
            QImage mask(room.size(), QImage::Format_Alpha8);
            mask.fill(0);
            QPainter q(&mask);
            q.setRenderHint(QPainter::Antialiasing);
            q.setTransform(all * QTransform::fromTranslate(-room.x(), -room.y()));
            const auto lower = path.translated(0, high * 0.03);
            q.fillPath(lower, Qt::black);
            q.strokePath(lower, QPen(Qt::black, high * 0.05, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
            q.end();
            soften(mask, sigma);
            p.resetTransform();
            p.setOpacity(0.62);
            p.drawImage(room.topLeft(), mask);
            p.setOpacity(1);
            p.setTransform(all);
        }
    }
    p.fillPath(path, QColor(title.colour).isValid() ? QColor(title.colour) : QColor(Qt::white));
    return out;
}

QImage Bake::sheet(const QList<QImage>& pictures, const QList<double>& times, int across, const QString& title, const QString& facts) {
    QSize one;
    for (const auto& p : pictures)
        if (!p.isNull()) { one = p.size(); break; }
    if (one.isEmpty())
        return {};
    const int gap = 16, edge = 32, head = 92, foot = 26, down = int((pictures.size() + across - 1) / across);
    QImage    out(2 * edge + across * one.width() + (across - 1) * gap, head + edge + down * (one.height() + foot) + (down - 1) * gap, QImage::Format_RGB32);
    out.fill(QColor("#ffffff"));
    QPainter p(&out);
    p.setRenderHints(QPainter::Antialiasing | QPainter::SmoothPixmapTransform);
    QFont font("Inter");
    font.setPixelSize(24), font.setWeight(QFont::DemiBold);
    p.setFont(font), p.setPen(QColor("#1d1d1f"));
    p.drawText(QRect(edge, 22, out.width() - 2 * edge, 32), Qt::AlignLeft | Qt::AlignVCenter, p.fontMetrics().elidedText(title, Qt::ElideMiddle, out.width() - 2 * edge));
    font.setPixelSize(15), font.setWeight(QFont::Normal);
    p.setFont(font), p.setPen(QColor("#6e6e73"));
    p.drawText(QRect(edge, 54, out.width() - 2 * edge, 22), Qt::AlignLeft | Qt::AlignVCenter, facts);
    for (int i = 0; i < pictures.size(); ++i) {
        const QPoint at(edge + i % across * (one.width() + gap), head + i / across * (one.height() + foot + gap));
        if (pictures[i].isNull())
            p.fillRect(QRect(at, one), QColor("#e5e5ea"));
        else
            p.drawImage(QRect(at, one), pictures[i]);
        p.drawText(QRect(at.x(), at.y() + one.height() + 4, one.width(), foot - 4), Qt::AlignLeft | Qt::AlignVCenter, Media::clock(times.value(i)));
    }
    return out;
}

// ---- plans -----------------------------------------------------------------------------------------------------------------

namespace {
    // The inputs and the graph that make one picture and one sound out of all pieces.
    struct Graph {
        QStringList inputs, parts;                             // of the command line, and of -filter_complex
        QString     video, audio;                              // the names of what comes out; empty: there is none
        QSize       size;                                      // of the picture
        double      rate = 25;
        QList<int>  drawn;                                     // titles that must be painted first
    };
    Graph graphOf(const Film& film, const Bake::Known& known, const Wish& wish, bool picture, bool sound) {
        Graph      g;
        const auto first = known.value(film.pieces.first().source);
        g.rate = first.rate > 0 ? first.rate : 25;
        const QSize whole(even(first.wide), even(first.high)); // before it is turned
        QString     layout = "stereo";
        if (film.sound.isEmpty() && std::all_of(film.pieces.begin(), film.pieces.end(), [&](const Piece& p) { const auto f = known.value(p.source); const auto* a = f.first("audio"); return a && a->channels == 6; }))
            layout = "5.1";
        const bool heard = sound && !film.silent && film.sound.isEmpty();
        QString    chain;
        for (int i = 0; i < film.pieces.size(); ++i) {
            const auto& p = film.pieces[i];
            const auto  f = known.value(p.source);
            const bool  part = p.from > 0.0005 || p.to < f.length - 0.0005;
            if (picture && wish.hardware && decodes(f))
                g.inputs << DECODE;                            // what it cannot read, the processor reads
            if (part)
                g.inputs << "-ss" << n(p.from) << "-t" << n(p.to - p.from);
            g.inputs << Input::of(p.source);
            const auto fades = [&](const char* name) {
                QString all;
                if (p.fadeIn > 0)
                    all += QStringLiteral(",%1=t=in:st=0:d=%2").arg(name, n(p.fadeIn, 3));
                if (p.fadeOut > 0)
                    all += QStringLiteral(",%1=t=out:st=%2:d=%3").arg(name, n(p.length() - p.fadeOut, 3), n(p.fadeOut, 3));
                return all;
            };
            if (picture) {
                QString v = f.first("video") ? QStringLiteral("[%1:v:0]").arg(i) : QStringLiteral("color=black:s=%1x%2:r=%3:d=%4,").arg(whole.width()).arg(whole.height()).arg(n(g.rate, 3), n(p.length(), 3));
                v += p.speed == 1 ? QStringLiteral("null") : QStringLiteral("setpts=PTS/%1").arg(n(p.speed, 4)); // time 0 is the cut, for picture and sound alike
                if (f.interlaced)
                    v += ",bwdif=mode=send_frame:deint=interlaced";
                if (const double seen = f.turn % 180 ? f.high : f.wide; f.coded[0] > 0 && std::abs(seen - f.coded[0]) > 1)
                    v += ",scale=trunc(iw*sar/2)*2:ih,setsar=1";
                if (QSize(even(f.wide), even(f.high)) != whole)
                    v += QStringLiteral(",scale=%1:%2:force_original_aspect_ratio=decrease:flags=lanczos,pad=%1:%2:-1:-1:black").arg(whole.width()).arg(whole.height());
                v += ",setsar=1";
                if (film.pieces.size() > 1 || p.speed != 1)
                    v += ",fps=" + n(g.rate, 6) + ":start_time=0,format=" + (first.depth() > 8 ? "yuv420p10le" : "yuv420p");
                g.parts << v + fades("fade") + QStringLiteral("[v%1]").arg(i);
                chain += QStringLiteral("[v%1]").arg(i);
            }
            if (heard) {
                const auto* a = f.first("audio");
                const auto  form = QStringLiteral("aresample=48000:async=1:first_pts=0,aformat=sample_fmts=fltp:channel_layouts=%1").arg(layout);
                QString     s = a && p.volume > 0 ? QStringLiteral("[%1:a:%2]%3").arg(i).arg(std::min(wish.voice, f.count("audio") - 1)).arg(form) : QStringLiteral("anullsrc=r=48000:cl=%1").arg(layout);
                if (a && p.volume > 0) {
                    if (p.speed != 1)
                        s += ',' + tempo(p.speed);
                    if (p.volume != 1)
                        s += ",volume=" + n(p.volume, 3);
                }
                // As long as the picture, or the pieces would drift apart.
                g.parts << s + ",apad,atrim=duration=" + n(p.length()) + fades("afade") + QStringLiteral("[a%1]").arg(i);
                chain += QStringLiteral("[a%1]").arg(i);
            }
        }
        const auto count = film.pieces.size();
        if (count > 1) {
            g.parts << chain + QStringLiteral("concat=n=%1:v=%2:a=%3%4%5").arg(count).arg(picture ? 1 : 0).arg(heard ? 1 : 0).arg(picture ? "[v]" : "", heard ? "[a]" : "");
            g.video = picture ? "[v]" : "", g.audio = heard ? "[a]" : "";
        } else
            g.video = picture ? "[v0]" : "", g.audio = heard ? "[a0]" : "";
        int inputs = int(count);
        if (sound && !film.sound.isEmpty()) {
            if (film.soundAt > 0)
                g.inputs << "-ss" << n(film.soundAt);
            g.inputs << Input::of(film.sound);
            g.parts << QStringLiteral("[%1:a:0]aresample=48000:async=1:first_pts=0,aformat=sample_fmts=fltp:channel_layouts=stereo,apad,atrim=duration=%2[own]").arg(inputs++).arg(n(film.length()));
            g.audio = "[own]";
        }
        if (!picture)
            return g;

        int        names = 0;
        const auto then  = [&](const QString& filter) { const auto to = QStringLiteral("[p%1]").arg(names++); g.parts << g.video + filter + to; g.video = to; };
        QSize      size  = whole;
        QStringList turned;
        if (film.turn == 90) turned << "transpose=1";
        if (film.turn == 180) turned << "hflip" << "vflip";
        if (film.turn == 270) turned << "transpose=2";
        if (film.turn % 180) size.transpose();
        if (film.mirror) turned << "hflip";
        if (film.upside) turned << "vflip";
        if (!turned.isEmpty())
            then(turned.join(','));
        for (const auto& b : film.patches) {                   // down to a few cells and up again: what is gone cannot be calculated back
            const int w = std::min(even(b.where.width() * size.width()), size.width()), h = std::min(even(b.where.height() * size.height()), size.height());
            const int x = std::clamp(int(b.where.x() * size.width()) & ~1, 0, size.width() - w), y = std::clamp(int(b.where.y() * size.height()) & ~1, 0, size.height() - h);
            const int cells = 8, cw = w >= h ? cells : std::max(2, cells * w / h), ch = w >= h ? std::max(2, cells * h / w) : cells, k = names++;
            g.parts << g.video + QStringLiteral("split[c%1][d%1]").arg(k);
            g.parts << QStringLiteral("[d%1]crop=%2:%3:%4:%5,scale=%6:%7:flags=area,scale=%2:%3:flags=bicubic[e%1]").arg(k).arg(w).arg(h).arg(x).arg(y).arg(cw).arg(ch);
            g.video = QStringLiteral("[p%1]").arg(names++);
            g.parts << QStringLiteral("[c%1][e%1]overlay=%2:%3:enable='between(t,%4,%5)'%6").arg(k).arg(x).arg(y).arg(n(b.from, 3), n(b.to, 3), g.video);
        }
        for (int i = 0; i < film.titles.size(); ++i) {
            const auto&  t = film.titles[i];
            const double soft = std::min(0.25, (t.to - t.from) / 4);
            g.drawn << i;
            g.inputs << "-i" << QStringLiteral("title-%1.png").arg(i);
            g.parts << QStringLiteral("[%1:v]format=rgba,loop=loop=-1:size=1,setpts=N/%2/TB,trim=end=%3,fade=t=in:st=%4:d=%5:alpha=1,fade=t=out:st=%6:d=%5:alpha=1[t%7]").arg(inputs++).arg(n(g.rate, 4), n(t.to, 3), n(t.from, 3), n(soft, 3), n(t.to - soft, 3)).arg(i);
            const auto to = QStringLiteral("[p%1]").arg(names++);
            g.parts << g.video + QStringLiteral("[t%1]overlay=eof_action=pass:enable='between(t,%2,%3)'%4").arg(i).arg(n(t.from, 3), n(t.to, 3), to);
            g.video = to;
        }
        if (film.cropped()) {
            const int w = std::min(even(film.crop.width() * size.width()), size.width()), h = std::min(even(film.crop.height() * size.height()), size.height());
            then(QStringLiteral("crop=%1:%2:%3:%4").arg(w).arg(h).arg(std::clamp(int(film.crop.x() * size.width()) & ~1, 0, size.width() - w)).arg(std::clamp(int(film.crop.y() * size.height()) & ~1, 0, size.height() - h)));
            size = {w, h};
        }
        g.size = size;
        return g;
    }
    // Light brighter than a screen of today shows, brought down to it.
    const QString DOWN = "zscale=t=linear:npl=203,format=gbrpf32le,zscale=p=bt709,tonemap=mobius:desat=0,zscale=t=bt709:m=bt709:r=tv,format=yuv420p";

    // Everything that is encoded as a film goes through here, whether all of it or the few pictures around a cut: another
    // program that does it faster has to stand in for this one function only.
    struct Encode {
        QStringList inputs, maps, more, out;                   // files; which streams; sound, words and the container; the name
        QString     graph;                                     // empty: the pictures as they are
        QString     codec = "h264", to = "mp4";
        double      value = 20;                                // CRF, or QP of the graphics processor
        double      bits  = 0;                                 // if it has to meet a size
        bool        hardware = false, ten = false, edge = false; // edge: a few pictures between copied ones, as good as they
        QString     sink;                                      // of the sound, while it only looks at the film
        double      length = 0;
    };
    QList<Step> encode(const Encode& e) {
        const auto  k = [](double b) { return QString::number(std::max(1, int(b / 1000))) + "k"; };
        QStringList video;
        if (e.hardware)
            video << "-c:v" << e.codec + "_vaapi" << (e.bits > 0 ? QStringList{"-rc_mode", "VBR", "-b:v", k(e.bits), "-maxrate", k(e.bits * 1.5), "-bufsize", k(e.bits * 3)} : QStringList{"-rc_mode", "CQP", "-qp", QString::number(int(std::lround(e.value)))});
        else if (e.codec == "vp9")
            video << "-c:v" << "libvpx-vp9" << "-row-mt" << "1" << "-deadline" << "good" << "-cpu-used" << "4" << (e.bits > 0 ? QStringList{"-b:v", k(e.bits)} : QStringList{"-crf", QString::number(int(e.value)), "-b:v", "0"});
        else if (e.codec == "av1")
            video << "-c:v" << "libsvtav1" << "-preset" << "8" << (e.bits > 0 ? QStringList{"-b:v", k(e.bits), "-svtav1-params", "rc=1"} : QStringList{"-crf", QString::number(int(e.value))});
        else
            video << "-c:v" << (e.codec == "hevc" ? "libx265" : "libx264") << "-preset" << (e.edge ? "veryfast" : "medium") << (e.bits > 0 ? QStringList{"-b:v", k(e.bits)} : QStringList{"-crf", n(e.value, 1)});
        if (e.codec == "hevc" && !e.hardware)
            video << "-x265-params" << "log-level=error";
        if (e.codec == "hevc" && (e.to == "mp4" || e.to == "mov"))
            video << "-tag:v" << "hvc1";                       // or players of Apple do not know it
        video << "-enc_time_base" << "filter";                 // a picture is shown when it was shown, not at the next beat
        const auto        graph = e.graph.isEmpty() ? QStringList() : QStringList{"-filter_complex", e.graph};
        const QStringList head  = (e.hardware ? OPEN : QStringList()) + e.inputs;
        QList<Step>       steps;
        const bool        twice = e.bits > 0 && !e.hardware && e.codec != "av1"; // to meet a size, it looks at the film first
        const auto        pass  = [&](int i) { return e.codec == "hevc" ? QStringList{"-x265-params", QStringLiteral("log-level=error:pass=%1:stats=pass.log").arg(i)} : QStringList{"-pass", QString::number(i), "-passlogfile", "pass"}; };
        if (twice)
            steps << Step{{"ffmpeg", QUIET + head + QStringList{"-filter_complex", e.graph + e.sink, "-map", "[out]", "-an"} + video + pass(1) + QStringList{"-f", "null", "-"}, {}}, "Looking at the film", e.length, 0.4, {}};
        steps << Step{{"ffmpeg", QUIET + head + graph + e.maps + video + (twice ? pass(2) : QStringList()) + e.more + e.out, {}}, "Encoding", e.length, twice ? 0.6 : 1, {}};
        return steps;
    }

    QString painted(const Film& film, const QSize& size, const QString& folder) {
        for (int i = 0; i < film.titles.size(); ++i)
            if (!Bake::paint(film.titles[i], size).save(folder + QStringLiteral("/title-%1.png").arg(i)))
                return "There is no room for temporary files.";
        return {};
    }
}

Plan Bake::plan(const Film& given, const Known& known, const Wish& wish, double speed) {
    Plan plan;
    Film film = given;
    if (wish.to_ > wish.from && (wish.from > 0 || wish.to_ < film.length() - Film::LEAST))
        film.keepRange(wish.from, wish.to_);
    if (film.pieces.isEmpty()) {
        plan.trouble = "There is nothing in it.";
        return plan;
    }
    for (const auto& p : film.pieces)
        if (const auto f = known.value(p.source); f.streams.isEmpty()) {
            plan.trouble = f.trouble.isEmpty() ? QStringLiteral("“%1” cannot be read.").arg(Media::name(p.source)) : f.trouble;
            return plan;
        }
    const auto   source = film.pieces.first().source;
    const auto   facts  = known.value(source);
    const double length = film.length();
    const bool   seen   = std::any_of(film.pieces.begin(), film.pieces.end(), [&](const Piece& p) { return known.value(p.source).first("video"); });
    const bool   heard  = wish.sound && (!film.sound.isEmpty() || (!film.silent && std::any_of(film.pieces.begin(), film.pieces.end(), [&](const Piece& p) { return known.value(p.source).first("audio"); })));
    const bool   edited = film.pieces.size() > 1 || film.pieces.first().speed != 1 || film.pieces.first().from > 0.001;
    if (wish.kind != "sound" && !seen) {
        plan.trouble = "There is no picture in it.";
        return plan;
    }
    if (wish.kind == "sound" && !heard) {
        plan.trouble = "There is no sound in it.";
        return plan;
    }
    const auto out = "out." + wish.to;
    plan.result    = out;

    // ---- the words that are said ----
    const bool worded = wish.kind == "film" && !wish.words.isEmpty() && !wish.wordsFrom.isEmpty();
    QString    text;
    if (worded) {
        bool       track = false;
        const int  number = wish.wordsFrom.toInt(&track);
        const auto from   = track ? source : wish.wordsFrom;
        const bool styled = !edited && (track ? facts.streams.size() && std::any_of(facts.streams.begin(), facts.streams.end(), [&](const Stream& s) { return s.kind == "subtitle" && s.index == number && s.codec == "ass"; }) : wish.wordsFrom.endsWith(".ass", Qt::CaseInsensitive));
        text = styled ? "words.ass" : "words.srt";             // letters and colours of their own stay, unless the film was cut
        plan.steps << Step{{"ffmpeg", QUIET + Input::of(from) + QStringList{"-map", track ? QStringLiteral("0:s:%1").arg(number) : QStringLiteral("0:s:0"), text}, {}}, "Reading the subtitles", 0, 0.02, {}};
        if (!styled)
            plan.steps << Step{{}, "Placing the subtitles", 0, 0, [film, source](const QString& folder) -> QString {
                QFile f(folder + "/words.srt");
                if (!f.open(QIODevice::ReadOnly))
                    return "The subtitles cannot be read.";
                const auto moved = words(f.readAll(), film, source);
                f.close();
                return f.open(QIODevice::WriteOnly) && f.write(moved.isEmpty() ? "1\n00:00:00,000 --> 00:00:00,001\n \n" : moved) >= 0 ? QString() : "There is no room for temporary files.";
            }};
    }

    // ---- nothing is encoded again ----
    if (wish.codec == "copy" && (wish.kind == "film" || wish.kind == "sound")) {
        const bool sound = wish.kind == "sound";
        if (auto why = whyExact(film, known, wish.to); !why.isEmpty() && !sound) {
            plan.trouble = "It has to be encoded again: " + why + ".";
            return plan;
        }
        if (wish.words == "burnt") {
            plan.trouble = "It has to be encoded again: the subtitles become part of the picture.";
            return plan;
        }
        const auto  cut  = [&](const Piece& p) { return p.from > 0.0005 ? QStringList{"-ss", n(p.from + 0.001), "-t", n(p.to - p.from)} : p.to < facts.length - 0.0005 ? QStringList{"-t", n(p.to - p.from)} : QStringList(); };
        QStringList map  = sound ? QStringList{"-map", QStringLiteral("0:a:%1").arg(wish.voice)} : QStringList{"-map", "0:v:0?"};
        if (!sound && heard && film.sound.isEmpty())
            map << "-map" << "0:a?";
        QStringList turn;
        if (film.turn)
            turn << "-display_rotation:v:0" << QString::number(-(facts.turn + film.turn) % 360);
        const bool  one  = film.pieces.size() == 1;
        QStringList from = turn;
        double      bits = facts.bits;
        if (one)
            from += cut(film.pieces.first()) + Input::of(source);
        else {
            for (int i = 0; i < film.pieces.size(); ++i)
                plan.steps << Step{{"ffmpeg", QUIET + cut(film.pieces[i]) + Input::of(source) + map + QStringList{"-c", "copy", "-avoid_negative_ts", "make_zero", QStringLiteral("part-%1.%2").arg(i).arg(sound ? "mka" : "mkv")}, {}}, "Copying", film.pieces[i].length(), film.pieces[i].length() / length, {}};
            plan.steps << Step{{}, "Joining", 0, 0, [count = film.pieces.size(), sound](const QString& folder) -> QString {
                QFile f(folder + "/parts.txt");
                if (!f.open(QIODevice::WriteOnly))
                    return "There is no room for temporary files.";
                for (int i = 0; i < count; ++i)
                    f.write(QStringLiteral("file part-%1.%2\n").arg(i).arg(sound ? "mka" : "mkv").toUtf8());
                return {};
            }};
            from << "-f" << "concat" << "-safe" << "1" << "-i" << "parts.txt";
            map = QStringList{"-map", "0"};
        }
        int inputs = 1;
        QStringList more, also;
        if (!sound && !film.sound.isEmpty()) {
            if (film.soundAt > 0)
                more << "-ss" << n(film.soundAt);
            more += Input::of(film.sound);
            also << "-map" << QStringLiteral("%1:a:0").arg(inputs++);
        }
        if (worded) {
            more << "-i" << text;
            also << "-map" << QStringLiteral("%1:s:0").arg(inputs++) << "-c:s" << (wish.to == "mp4" || wish.to == "mov" ? "mov_text" : wish.to == "webm" ? "webvtt" : text.endsWith("ass") ? "ass" : "srt");
        }
        QStringList codecs{"-c", "copy"};
        if (!film.sound.isEmpty())
            codecs += soundAs(wish.to, 80, 2, 0) + QStringList{"-t", n(length)};
        if (sound && !holds(wish.to, "audio", facts.first("audio")->codec)) {
            plan.trouble = QStringLiteral("%1 does not hold %2.").arg(wish.to.toUpper(), facts.first("audio")->codec.toUpper());
            return plan;
        }
        if (sound)
            bits = facts.first("audio")->bits > 0 ? facts.first("audio")->bits : 160'000;
        plan.steps << Step{{"ffmpeg", QUIET + from + more + map + also + codecs + QStringList{"-avoid_negative_ts", "make_zero"} + (edited ? QStringList{"-map_chapters", "-1"} : QStringList()) + faststart(wish.to) + QStringList{out}, {}}, "Copying", length, 1, {}};
        plan.bytes   = bits / 8 * length;
        plan.seconds = 1 + plan.bytes / 250e6 * (one ? 1 : 2);
        plan.how     = one && !edited ? "Nothing is encoded again: the film stays as it is." : "Nothing is encoded again. Every cut is at a key frame.";
        return plan;
    }

    // ---- sound alone ----
    if (wish.kind == "sound") {
        const auto g = graphOf(film, known, wish, false, true);
        plan.steps << Step{{"ffmpeg", QUIET + g.inputs + QStringList{"-filter_complex", g.parts.join(';'), "-map", g.audio, "-vn"} + soundAs(wish.to, wish.quality, 2, 0) + faststart(wish.to) + QStringList{out}, {}}, "Encoding", length, 1, {}};
        const double bits = wish.to == "wav" ? 1'536'000 : wish.to == "flac" ? 850'000 : (96 + 1.6 * wish.quality) * 1000 * (wish.to == "opus" ? 0.75 : 1);
        plan.bytes = bits / 8 * length, plan.seconds = 1 + length / 90;
        plan.how   = wish.to == "wav" || wish.to == "flac" ? "The sound stays exactly as it is." : "The sound is encoded again.";
        return plan;
    }

    // ---- pictures ----
    if (wish.kind == "sheet") {
        const int     count = wish.across * wish.down;
        QList<double> times;
        for (int i = 0; i < count; ++i)
            times << length * (i + 0.5) / count;
        for (int i = 0; i < count; ++i) {
            const auto  at = film.at(times[i]);
            const auto  f  = known.value(film.pieces[at.piece].source);
            if (!f.first("video"))
                continue;                                      // its place stays grey
            plan.steps << Step{{"ffmpeg", QUIET + QStringList{"-ss", n(std::min(at.source, std::max(0., f.length - 0.5)))} + Input::of(f.path) + QStringList{"-frames:v", "1", "-vf", QStringLiteral("scale=trunc(iw*sar/2)*2:ih,setsar=1,") + (f.hdr() ? DOWN + ',' : QString()) + "scale=480:-2:flags=lanczos", QStringLiteral("still-%1.png").arg(i)}, {}}, "Looking through the film", 0, 1. / count, {}};
        }
        // Of the first part that has a picture: a film may begin with sound alone.
        const auto of   = known.value(std::find_if(film.pieces.begin(), film.pieces.end(), [&](const Piece& p) { return known.value(p.source).first("video"); })->source);
        const auto told = QStringList{Media::clock(length), QStringLiteral("%1 × %2").arg(of.wide).arg(of.high), QStringLiteral("%1 fps").arg(of.rate, 0, 'g', 4), of.first("video")->codec.toUpper(), Media::size(of.size)}.join("   ");
        plan.steps << Step{{}, "Drawing", 0, 0.02, [times, count, across = wish.across, told, out, name = Media::name(source)](const QString& folder) -> QString {
            QList<QImage> all;
            for (int i = 0; i < count; ++i)
                all << QImage(folder + QStringLiteral("/still-%1.png").arg(i));
            const auto done = sheet(all, times, across, name, told);
            return done.isNull() ? "No picture could be read." : done.save(folder + '/' + out, nullptr, 92) ? QString() : "The picture cannot be written.";
        }};
        plan.bytes = 60e3 * count, plan.seconds = 1 + 0.35 * count;
        plan.how   = QStringLiteral("%1 pictures, %2 apart, on one page.").arg(count).arg(Media::clock(length / count));
        return plan;
    }
    Wish w = wish;
    if (w.kind == "frame") {                                   // the one that is seen at that time began a little earlier
        const double at = std::clamp(w.from - 0.5 / std::max(facts.rate, 1.), 0., std::max(0., length - 0.1));
        film.keepRange(at, std::min(length, at + 0.5));
    }
    auto  g     = graphOf(film, known, w, true, w.kind == "film" && heard);
    QSize size  = sizeOf(film, known, w.high);
    const QSize before(even(film.turn % 180 ? facts.high : facts.wide), even(film.turn % 180 ? facts.wide : facts.high)); // titles are drawn before it is cropped
    if (!film.titles.isEmpty())
        plan.steps << Step{{}, "Drawing the titles", 0, 0, [film, before](const QString& folder) { return painted(film, before, folder); }};
    QStringList tail;
    const double rate = w.rate > 0 ? std::min(w.rate, 240.) : g.rate;
    if (w.rate > 0 && w.kind != "frames")
        tail << "fps=" + n(w.rate, 3);
    const bool still = w.kind == "frame" || w.kind == "frames";
    const bool ten   = facts.depth() > 8 && (w.codec == "hevc" || w.codec == "av1") && !still && w.kind == "film";
    if (facts.hdr() && !ten)
        tail << DOWN;
    if (size != g.size)
        tail << QStringLiteral("scale=%1:%2:flags=lanczos").arg(size.width()).arg(size.height());
    const auto graph = [&](const QString& more) {
        auto all = tail;
        if (!more.isEmpty())
            all << more;
        return (g.parts + QStringList{g.video + (all.isEmpty() ? "null" : all.join(',')) + "[out]"}).join(';');
    };
    if (still) {
        const bool many = w.kind == "frames";
        const auto name = many ? "frames/%05d." + w.to : out;
        if (many) {
            plan.steps << Step{{}, "", 0, 0, [](const QString& folder) { return QDir(folder).mkpath("frames") ? QString() : "There is no room for temporary files."; }};
            plan.result = "frames";
        }
        plan.steps << Step{{"ffmpeg", QUIET + g.inputs + QStringList{"-filter_complex", graph(many ? "fps=" + n(1 / w.every, 5) : QString()), "-map", "[out]", "-an"} + (many ? QStringList() : QStringList{"-frames:v", "1", "-update", "1"}) + (w.to == "jpg" ? QStringList{"-q:v", QString::number(std::clamp(int(std::lround(16 - 0.15 * w.quality)), 1, 31)), "-pix_fmt", "yuvj420p"} : w.to == "webp" ? QStringList{"-quality", QString::number(w.quality)} : QStringList()) + QStringList{name}, {}}, "Writing the pictures", many ? length : 0, 1, {}};
        const double count = many ? std::max(1., std::floor(length / w.every)) : 1, each = double(size.width()) * size.height() * (w.to == "png" || w.to == "tiff" ? 1.3 : 0.18);
        plan.bytes = each * count, plan.seconds = 1 + (many ? length * g.rate * facts.wide * facts.high / 6e8 : 0.5) + count * size.width() * size.height() / (w.to == "png" ? 2e7 : 1e8);
        plan.how   = many ? QStringLiteral("%1 pictures in a folder.").arg(int(count)) : "One picture, exactly as it is in the film.";
        return plan;
    }
    if (w.kind == "moving") {
        QStringList how;
        QString     last;
        if (w.to == "gif")
            last = "split[ga][gb];[ga]palettegen=stats_mode=diff[gp];[gb][gp]paletteuse=dither=sierra2_4a:diff_mode=rectangle", how = {"-loop", "0"};
        else if (w.to == "webp")
            how = {"-c:v", "libwebp_anim", "-lossless", "0", "-q:v", QString::number(w.quality), "-loop", "0"};
        else
            how = {"-c:v", "libsvtav1", "-preset", "6", "-crf", QString::number(int(crf("av1", w.quality, false))), "-pix_fmt", "yuv420p10le", "-svtav1-params", "log-level=0", "-f", "avif", "-loop", "0"};
        plan.steps << Step{{"ffmpeg", QUIET + g.inputs + QStringList{"-filter_complex", graph(last), "-map", "[out]", "-an"} + how + QStringList{out}, {}}, "Encoding", length, 1, {}};
        const double pixels = double(size.width()) * size.height() * rate * length;
        plan.bytes = w.to == "gif" ? pixels * 0.45 : w.to == "webp" ? pixels * 0.03 * std::pow(2, (w.quality - 70) / 25.) : bitsFor(size, rate, "av1", w.quality, false) / 8 * length;
        plan.seconds = 1 + pixels / (w.to == "gif" ? 5e7 : w.to == "webp" ? 6e6 : 2.5e7) / speed;
        plan.how     = QStringLiteral("%1 × %2 at %3 pictures a second, over and over, without sound.").arg(size.width()).arg(size.height()).arg(rate, 0, 'g', 4);
        return plan;
    }

    // ---- a film, encoded again ----
    if (worded && w.words == "burnt")
        tail << "subtitles=" + text;
    const bool   hard   = w.hardware && (w.codec == "h264" || w.codec == "hevc");
    const auto   codec  = w.to == "webm" && w.codec != "av1" ? QStringLiteral("vp9") : w.codec;
    const int    voices = g.parts.join(' ').contains("channel_layouts=5.1") ? 6 : 2;
    const double voice  = g.audio.isEmpty() ? 0 : w.megabytes > 0 ? std::clamp(w.megabytes * 8e6 / length * 0.08, 48'000., 192'000.) : (96 + 1.6 * w.quality) * 1000 * voices / 2;
    double       bits = bitsFor(size, rate, codec, w.quality, hard);
    if (const auto* v = facts.first("video")) {                // more than there was before is of no use
        const double was = v->bits > 0 ? v->bits : facts.bits * 0.92, part = double(size.width()) * size.height() / std::max(1., double(facts.wide) * facts.high);
        if (was > 0)
            bits = std::min(bits, was * std::pow(part, 0.75) * (codec == "h264" && v->codec != "h264" ? 1.6 : 1.1));
    }
    if (w.megabytes > 0) {
        bits = (w.megabytes * 8e6 * 0.975) / length - voice;   // a little for the container
        if (bits < 40'000) {
            plan.trouble = QStringLiteral("%1 cannot be that small. At least %2 are needed.").arg(Media::clock(length), Media::size((voice + 40'000) * length / 8 / 0.975));
            return plan;
        }
        plan.limit = w.megabytes * 1e6, plan.videoBits = bits;
    }
    if (wish.render) {                                         // it says itself how it encodes; the arguments tell only what
        auto own   = wish;
        own.render = false;
        plan.instead = std::make_shared<Plan>(Bake::plan(given, known, own, speed));
        QStringList ask{"--codec", codec, "--quality", QString::number(std::clamp(w.quality, 1, 100)), "--by", w.hardware ? "auto" : "cpu", "--progress"};
        if (w.megabytes > 0)
            ask << "--size" << n(w.megabytes, 2);
        const auto& p = film.pieces.first();
        const bool  plain = film.pieces.size() == 1 && p.plain() && film.plainPicture() && film.sound.isEmpty() && !film.silent && !worded && w.rate <= 0 && w.voice == 0 && facts.count("audio") < 2;
        if (plain) {                                           // the film as it is: then even reading it can be left to the graphics processor
            ask << "--encode";
            if (p.from > 0.0005 || p.to < facts.length - 0.0005)
                ask << "--from" << n(p.from) << "--to" << n(p.to);
            if (w.high > 0)
                ask << "--height" << QString::number(std::min(size.width(), size.height()));
            if (g.audio.isEmpty())
                ask << "--silent";
            ask << source << out;
        } else {
            auto soft     = w;
            soft.hardware = false;                             // which device reads the files is for it to say
            const auto soundly = graphOf(film, known, soft, true, !g.audio.isEmpty());
            ask << "--length" << n(length) << "--" << soundly.inputs;
            if (worded && w.words == "soft")
                ask << "-i" << text;
            ask << "-filter_complex" << graph(ten ? "format=yuv420p10le" : "format=yuv420p") << "-map" << "[out]";
            if (!g.audio.isEmpty())
                ask << "-map" << g.audio;
            if (worded && w.words == "soft")
                ask << "-map" << QStringLiteral("%1:s:0").arg(int(film.pieces.size()) + (film.sound.isEmpty() ? 0 : 1) + int(film.titles.size())) << "-c:s" << (w.to == "mp4" || w.to == "mov" ? "mov_text" : w.to == "webm" ? "webvtt" : text.endsWith("ass") ? "ass" : "srt");
            ask += g.audio.isEmpty() ? QStringList{"-an"} : soundAs(w.to, w.quality, voices, w.megabytes > 0 ? voice : 0);
            if (edited)
                ask << "-map_chapters" << "-1";
            ask << out;
        }
        plan.steps << Step{{"dynos-render", ask, {}}, "Encoding", length, 1, {}};
        plan.bytes   = w.megabytes > 0 ? w.megabytes * 1e6 * 0.98 : (bits + voice) / 8 * length;
        plan.seconds = 4 + double(size.width()) * size.height() * rate * length / cost(codec, hard) / speed * 1.3;
        static const QHash<QString, QString> called{{"h264", "H.264"}, {"hevc", "HEVC"}, {"vp9", "VP9"}, {"av1", "AV1"}};
        plan.how = QStringLiteral("%1 × %2, %3%4, encoded in the fastest way that keeps the quality, which is measured.").arg(size.width()).arg(size.height()).arg(called.value(codec), ten ? QStringLiteral(" with 10 bits") : QString());
        return plan;
    }
    // From the file to the encoder without leaving the graphics processor, if it only gets another size.
    const bool  direct = hard && film.pieces.size() == 1 && film.pieces.first().speed == 1 && film.pieces.first().fadeIn <= 0 && film.pieces.first().fadeOut <= 0 && film.plainPicture() && w.rate <= 0 && !(worded && w.words == "burnt") && !facts.turn && !facts.interlaced && (!facts.hdr() || ten) && facts.coded[0] == facts.wide && decodes(facts);
    const auto  form = hard ? (ten ? "format=p010,hwupload" : "format=nv12,hwupload") : ten ? "format=yuv420p10le" : "format=yuv420p";
    Encode      e;
    e.inputs = g.inputs, e.graph = graph(form);
    if (direct) {
        const auto heardOnly = graphOf(film, known, w, false, !g.audio.isEmpty());
        e.inputs = DECODE + QStringList{"-hwaccel_output_format", "vaapi"} + heardOnly.inputs;
        e.graph  = (heardOnly.parts + QStringList{QStringLiteral("[0:v:0]scale_vaapi=w=%1:h=%2:format=%3[out]").arg(size.width()).arg(size.height()).arg(ten ? "p010" : "nv12")}).join(';');
    }
    e.maps = QStringList{"-map", "[out]"};
    if (!g.audio.isEmpty())
        e.maps << "-map" << g.audio, e.sink = ";" + g.audio + "anullsink";
    if (worded && w.words == "soft") {
        e.inputs << "-i" << text;
        e.maps << "-map" << QStringLiteral("%1:s:0").arg(int(film.pieces.size()) + (film.sound.isEmpty() ? 0 : 1) + int(film.titles.size())) << "-c:s" << (w.to == "mp4" || w.to == "mov" ? "mov_text" : w.to == "webm" ? "webvtt" : text.endsWith("ass") ? "ass" : "srt");
    }
    e.codec = codec, e.to = w.to, e.value = crf(codec, w.quality, hard), e.bits = w.megabytes > 0 ? bits : 0, e.hardware = hard, e.ten = ten, e.length = length;
    e.more  = (g.audio.isEmpty() ? QStringList{"-an"} : soundAs(w.to, w.quality, voices, w.megabytes > 0 ? voice : 0)) + (edited ? QStringList{"-map_chapters", "-1"} : QStringList()) + faststart(w.to);
    e.out   = QStringList{out};
    plan.steps += encode(e);
    const bool twice = plan.steps.last().weight < 1;
    if (hard) {                                                // drivers have their moods: then the processor does it
        auto slow     = wish;
        slow.hardware = false;
        plan.instead  = std::make_shared<Plan>(Bake::plan(given, known, slow, 1));
    }
    plan.bytes   = w.megabytes > 0 ? w.megabytes * 1e6 * 0.98 : (bits + voice) / 8 * length;
    plan.seconds = 1 + double(size.width()) * size.height() * rate * length / cost(codec, hard) / speed * (twice ? 1.6 : 1);
    static const QHash<QString, QString> names{{"h264", "H.264"}, {"hevc", "HEVC"}, {"vp9", "VP9"}, {"av1", "AV1"}};
    plan.how = QStringLiteral("%1 × %2, %3%4, encoded %5.").arg(size.width()).arg(size.height()).arg(names.value(codec), ten ? QStringLiteral(" with 10 bits") : QString(), hard ? QStringLiteral("by the graphics processor") : QStringLiteral("by the processor"));
    return plan;
}

Plan Bake::join(const QStringList& parts, const QString& to, bool picture) {
    Plan plan;
    plan.result = "out." + to;
    plan.how    = "Nothing is encoded again.";
    QStringList from;
    if (parts.size() == 1)
        from = Input::of(parts.first());
    else {
        plan.steps << Step{{}, "Joining", 0, 0, [parts](const QString& folder) -> QString {
            QFile f(folder + "/parts.txt");
            if (!f.open(QIODevice::WriteOnly))
                return "There is no room for temporary files.";
            for (int i = 0; i < parts.size(); ++i) {           // links: so there is nothing in a name that must be escaped
                const auto link = QStringLiteral("part-%1.%2").arg(i).arg(QFileInfo(parts[i]).suffix());
                if (!QFile::link(parts[i], folder + '/' + link))
                    return "There is no room for temporary files.";
                f.write(("file " + link + "\n").toUtf8());
            }
            return {};
        }};
        from = {"-f", "concat", "-safe", "1", "-i", "parts.txt"};
    }
    plan.steps << Step{{"ffmpeg", QUIET + from + QStringList{"-map", "0", "-c", "copy"} + (picture && (to == "mp4" || to == "mov") ? QStringList{"-video_track_timescale", "600"} : QStringList()) + faststart(to) + QStringList{plan.result}, {}}, "Finishing", 0, 1, {}};
    return plan;
}

// ---- cutting without encoding ------------------------------------------------------------------------------------------------
//
// Pictures are stored as differences to others, so a copy can begin only at one that stands by itself and that nothing after
// it looks back over: in the order in which they are read, all before it are shown before it, and all after it later. A copy
// may end wherever that second rule holds, which is every few pictures. What lies between a cut and the next such places is
// encoded; it is little, so it is done very well.

Cuts Bake::cuts(const Film& film, const Known& known, const Marks& marks, const QString& to) {
    Cuts c;
    c.film = film;
    const auto no = [&](const QString& why) { c.why = why, c.parts.clear(); return c; };
    if (film.pieces.isEmpty())
        return no("there is nothing in it");
    if (film.mirror || film.upside || film.cropped())
        return no("the picture is mirrored or cropped");
    if (!film.titles.isEmpty() || !film.patches.isEmpty())
        return no("something is drawn on the picture");
    if (to != "mp4" && to != "mov" && to != "mkv")
        return no("this kind of file cannot be cut so");
    const auto first = known.value(film.pieces.first().source);
    for (qsizetype i = 0; i < c.film.pieces.size(); ++i) {
        auto&      p = c.film.pieces[i];
        const auto f = known.value(p.source);
        if (p.speed != 1)
            return no("a part has another speed");
        if (p.fadeIn > 0 || p.fadeOut > 0)
            return no("a part is faded");
        const auto* v = f.first("video");
        if (!v || v->codec != "h264" || f.depth() != 8 || !f.pixel.contains("420") || f.interlaced || !QStringList{"High", "Main", "Baseline", "Constrained Baseline"}.contains(v->profile))
            return no("only plain H.264 can be cut so");
        if (f.coded[0] != first.coded[0] || f.coded[1] != first.coded[1] || f.turn != first.turn || f.wide != first.wide || f.pixel != first.pixel)
            return no("its parts are of different kinds");
        const auto  m   = marks.value(p.source);
        const auto  all = m.size();
        const double gap = 1 / std::max(f.rate, 1.), tiny = gap / 50;
        if (all < 2)
            return no("the pictures around a cut could not be read");
        std::vector<double> before(size_t(all) + 1, -1e18), after(size_t(all) + 1, 1e18), shown;
        for (qsizetype k = 0; k < all; ++k)
            before[size_t(k) + 1] = std::max(before[size_t(k)], m[k].pts), shown.push_back(m[k].pts);
        for (qsizetype k = all; k-- > 0;)
            after[size_t(k)] = std::min(after[size_t(k) + 1], m[k].pts);
        std::sort(shown.begin(), shown.end());
        for (size_t k = 1; k < shown.size(); ++k)
            if (const double d = shown[k] - shown[k - 1]; d > 1e-5)
                c.still = std::min(c.still, d / 4);
        // A cut is at the picture that begins nearest to it.
        const auto near = [&](double t) { return std::lower_bound(shown.begin(), shown.end(), t - gap / 2); };
        const auto a = near(p.from), b = near(p.to);
        const bool whole = b == shown.end();
        if (a == shown.end() || *a > p.from + 1 || (whole ? shown.back() < p.to - 2 : *b > p.to + 1))
            return no("the pictures around a cut could not be read");
        const double from = *a, end = whole ? shown.back() + gap : *b;
        if (end - from < gap / 2)
            return no("a part is shorter than a picture");
        qsizetype start = -1, stop = -1;
        for (qsizetype k = 0; k < all && start < 0; ++k)
            if (m[k].key && m[k].pts >= from - tiny && before[size_t(k)] < m[k].pts && after[size_t(k) + 1] > m[k].pts)
                start = k;
        double last = end;
        if (start >= 0 && !whole) {
            for (qsizetype k = start + 1; k < all; ++k)
                if (after[size_t(k)] <= end + tiny && before[size_t(k)] < after[size_t(k)] && std::isfinite(m[k].dts) && std::isfinite(m[k - 1].dts))
                    stop = k;
            last = stop > 0 ? after[size_t(stop)] : from;
        }
        const double key = start >= 0 ? m[start].pts : end;
        if (start < 0 || last - key < 2 * gap - tiny)          // all of it is between two of them
            c.parts << Cuts::Part{p.source, from, end, false, -1, int(i)};
        else {
            if (key > from + tiny)
                c.parts << Cuts::Part{p.source, from, key, false, -1, int(i)};
            c.parts << Cuts::Part{p.source, key, last, true, whole ? -1 : m[stop].dts - std::min(gap, m[stop].dts - m[stop - 1].dts) / 2, int(i)};
            if (end > last + tiny)
                c.parts << Cuts::Part{p.source, last, end, false, -1, int(i)};
        }
        p.from = from, p.to = end;
    }
    for (const auto& p : std::as_const(c.parts))
        c.again += p.copy ? 0 : p.to - p.from;
    if (std::none_of(c.parts.begin(), c.parts.end(), [](const Cuts::Part& p) { return p.copy; }))
        return no("its parts are shorter than the way from one key frame to the next");
    return c;
}

QList<QByteArray> Bake::parameters(const QByteArray& h264) {   // the units between start codes, those of kind 7 and 8
    QList<QByteArray> all;
    const auto        code = QByteArray("\0\0\1", 3);
    for (auto at = h264.indexOf(code); at >= 0;) {
        const auto from = at + 3, next = h264.indexOf(code, from);
        auto       unit = h264.mid(from, next < 0 ? -1 : next - from);
        while (unit.endsWith('\0'))
            unit.chop(1);
        if (const int kind = unit.isEmpty() ? 0 : unit[0] & 31; (kind == 7 || kind == 8) && !all.contains(unit))
            all << unit;
        at = next;
    }
    return all;
}
namespace {
    // The number under which a set of parameters is known: an Exp-Golomb code. In an SPS it comes after profile and level.
    int numberOf(const QByteArray& unit) {
        QByteArray bytes;                                      // without the bytes that keep start codes out
        for (qsizetype i = 0; i < unit.size(); ++i)
            if (!(i > 1 && unit[i] == 3 && unit[i - 1] == 0 && unit[i - 2] == 0))
                bytes += unit[i];
        int        at  = (bytes[0] & 31) == 7 ? 32 : 8, zeros = 0, value = 0;
        const auto bit = [&] { const int b = at / 8 < bytes.size() ? bytes[at / 8] >> (7 - at % 8) & 1 : 1; ++at; return b; };
        while (zeros < 16 && !bit())
            ++zeros;
        for (int i = 0; i < zeros; ++i)
            value = value * 2 + bit();
        return (1 << zeros) - 1 + value;
    }
    void word(QByteArray& to, quint32 v, int bytes) { while (bytes--) to += char(v >> (8 * bytes) & 255); }
    quint32 wordAt(const QByteArray& b, qsizetype at) { return at + 4 > b.size() ? 0 : quint32(quint8(b[at])) << 24 | quint32(quint8(b[at + 1])) << 16 | quint32(quint8(b[at + 2])) << 8 | quint8(b[at + 3]); }
    constexpr int OWN = 13;                                    // the number of the parameters of what is encoded around the cuts
}
QByteArray Bake::head(const QList<QByteArray>& parameters) {   // ISO/IEC 14496-15, 5.3.3.1
    QHash<int, QByteArray> seen[2];
    QList<QByteArray>      sets[2];
    for (const auto& u : parameters) {
        const int which = (u[0] & 31) == 7 ? 0 : 1, id = numberOf(u);
        if (which == 0 && u.size() < 5)
            return {};
        if (seen[which].contains(id) && seen[which][id] != u)
            return {};
        if (!seen[which].contains(id))
            seen[which][id] = u, sets[which] << u;
    }
    if (sets[0].isEmpty() || sets[1].isEmpty() || sets[0].size() > 31)
        return {};
    // The most demanding one speaks for all.
    const auto  most = *std::max_element(sets[0].begin(), sets[0].end(), [](const QByteArray& a, const QByteArray& b) { return std::pair(quint8(a[1]), quint8(a[3])) < std::pair(quint8(b[1]), quint8(b[3])); });
    QByteArray  out;
    out += char(1), out += most.mid(1, 3), out += char(0xff);  // lengths of four bytes
    for (int which = 0; which < 2; ++which) {
        out += char(which == 0 ? 0xe0 | sets[0].size() : sets[1].size());
        for (const auto& u : std::as_const(sets[which]))
            word(out, quint32(u.size()), 2), out += u;
    }
    if (const int profile = quint8(most[1]); profile != 66 && profile != 77 && profile != 88)
        out += QByteArray("\xfd\xf8\xf8\0", 4);                // 4:2:0, 8 bits
    return out;
}
QString Bake::behead(const QString& film, const QByteArray& avcC) {
    // The index lies at the end of the file, so it can grow without anything that it points to being moved.
    QFile f(film);
    if (!f.open(QIODevice::ReadWrite))
        return "The finished file cannot be opened.";
    qint64 at = 0, moov = -1, all = f.size();
    while (at + 8 <= all) {
        f.seek(at);
        const auto top  = f.read(16);
        qint64     size = wordAt(top, 0);
        if (size == 1)
            size = qint64(wordAt(top, 8)) << 32 | wordAt(top, 12);
        else if (size == 0)
            size = all - at;
        if (size < 8)
            return "The finished file cannot be read.";
        if (top.mid(4, 4) == "moov")
            moov = at + size == all ? at : -2;
        at += size;
    }
    if (moov < 0 || all - moov > 1 << 28)
        return "The index of the finished file is not where it should be.";
    f.seek(moov);
    auto index = f.read(all - moov);
    // Down to the box, through those that hold others; each of them grows by as much.
    static const QHash<QByteArray, int> inside{{"moov", 8}, {"trak", 8}, {"mdia", 8}, {"minf", 8}, {"stbl", 8}, {"stsd", 16}, {"avc1", 86}, {"avc3", 86}};
    QList<qsizetype>     way;
    std::function<bool(qsizetype, qsizetype)> find = [&](qsizetype from, qsizetype to) {
        for (auto p = from; p + 8 <= to;) {
            const auto size = qsizetype(wordAt(index, p));
            const auto kind = index.mid(p + 4, 4);
            if (size < 8 || p + size > to)
                return false;
            if (kind == "avcC")
                return way << p, true;
            if (const int skip = inside.value(kind); skip && skip < size) {
                way << p;
                if (find(p + skip, p + size))
                    return true;
                way.removeLast();
            }
            p += size;
        }
        return false;
    };
    if (!find(0, index.size()))
        return "The finished file has no head for its pictures.";
    const auto old  = qsizetype(wordAt(index, way.last())), grown = avcC.size() + 8 - old;
    index.replace(way.last() + 8, old - 8, avcC);
    for (const auto p : std::as_const(way)) {
        QByteArray size;
        word(size, quint32(qsizetype(wordAt(index, p)) + grown), 4);
        index.replace(p, 4, size);
    }
    f.seek(moov);
    return f.write(index) == index.size() && f.resize(moov + index.size()) && f.flush() ? QString() : "There is no room for the finished file.";
}

Plan Bake::smart(const Cuts& c, const Known& known, const Wish& whole, double speed) {
    Plan         plan;
    const auto&  film   = c.film;
    const auto   source = film.pieces.first().source;
    const auto   facts  = known.value(source);
    const auto*  voice  = facts.first("audio");
    const double length = film.length();
    plan.result         = "out." + whole.to;
    if (!c.why.isEmpty()) {
        plan.trouble = "It has to be encoded again: " + c.why + ".";
        return plan;
    }
    const auto  part = [](qsizetype i) { return QStringLiteral("part-%1.ts").arg(i); };
    // How the parts are written: pictures alone, each with its parameters, on a clock of 90 kHz that keeps the time of all usual films.
    const QStringList raw{"-an", "-f", "mpegts", "-muxdelay", "0", "-muxpreload", "0"};
    double      at = 0;
    QByteArray  list;
    QStringList kinds, hashes;                                 // one part of each kind; the pairs to be compared
    QList<Step> looks;
    QSet<QString> had;
    for (qsizetype i = 0; i < c.parts.size(); ++i) {
        const auto&  p    = c.parts[i];
        const double seconds = p.to - p.from, q = c.still;
        const QStringList in{"-ss", n(std::max(0., p.from - q))};
        if (p.copy) {
            auto call = QUIET + (p.from > q ? in : QStringList()) + Input::of(p.source) + QStringList{"-map", "0:v:0", "-c", "copy", "-copypriorss:v", "0"};
            if (p.stop > -1)
                call << "-t" << n(p.stop - (p.from > q ? p.from - q : 0));
            plan.steps << Step{{"ffmpeg", call + raw + QStringList{part(i)}, {}}, "Copying", seconds, seconds / length, {}};
            // The first and the last pictures of what was copied must be those of the source, to the last bit.
            for (const double t : {p.from, std::max(p.from, p.to - 9 / std::max(facts.rate, 1.))}) {
                const auto   name = QString::number(hashes.size());
                const double span = std::min(8 / std::max(facts.rate, 1.), p.to - t);
                const auto   look = [&](const QString& file, double when, const QString& to) { return Step{{"ffmpeg", QUIET + QStringList{"-xerror", "-noautorotate"} + (when > q ? QStringList{"-ss", n(when - q), "-t", n(span)} : QStringList{"-t", n(span - q)}) + Input::of(file) + QStringList{"-map", "0:v:0", "-fps_mode", "passthrough", "-f", "framemd5", to}, {}}, "Comparing it with the source", 0, 0.01, {}}; };
                looks << look(p.source, t, "was-" + name) << look(plan.result, at + t - p.from, "is-" + name);
                hashes << name;
            }
        } else {
            const auto*  v = known.value(p.source).first("video");
            Encode       e;
            e.edge = true, e.length = seconds, e.value = 13, e.to = "ts";
            e.inputs = QStringList{"-noautorotate"} + (p.from > q ? in : QStringList()) + QStringList{"-t", n(seconds - (p.from > q ? 0 : q))} + Input::of(p.source);
            e.maps   = QStringList{"-map", "0:v:0"};
            e.more   = QStringList{"-profile:v", v->profile == "High" ? "high" : v->profile == "Main" ? "main" : "baseline", "-bf", QString::number(v->profile.contains("Baseline") || !facts.delay ? 0 : facts.delay == 1 ? 1 : 3), "-x264-params", QStringLiteral("sps-id=%1:open-gop=0").arg(OWN), "-fps_mode", "passthrough"};
            for (const auto& [name, value] : {std::pair{"-color_range", facts.range}, {"-colorspace", facts.matrix}, {"-color_primaries", facts.primaries}, {"-color_trc", facts.transfer}})
                if (!value.isEmpty() && value != "unknown" && value != "reserved")
                    e.more << name << value;
            e.more += raw;
            e.out = QStringList{part(i)};
            for (auto step : encode(e))
                step.says = "Encoding what is around the cuts", step.weight = seconds / length, plan.steps << step;
        }
        if (const auto kind = p.copy ? p.source : QString("own"); !had.contains(kind))
            had << kind, kinds << part(i);
        list += "file " + part(i).toUtf8() + "\nduration " + n(seconds).toUtf8() + "\n";
        at += seconds;
    }
    plan.steps << Step{{}, "Joining", 0, 0, [list](const QString& folder) -> QString {
        QFile f(folder + "/parts.txt");
        return f.open(QIODevice::WriteOnly) && f.write(list) == list.size() ? QString() : "There is no room for temporary files.";
    }};

    // ---- the sound: copied if it is one piece, otherwise joined sample by sample ----
    const bool  one   = film.pieces.size() == 1;
    const bool  heard = whole.sound && !film.silent && film.sound.isEmpty() && std::any_of(film.pieces.begin(), film.pieces.end(), [&](const Piece& p) { return known.value(p.source).first("audio"); });
    const bool  kept  = heard && one && film.pieces.first().volume == 1 && voice && holds(whole.to, "audio", voice->codec);
    QStringList in, map, sound;
    int         count = 0;
    if (kept || one) {                                         // it also tells the title, the place and the day
        const auto& p = film.pieces.first();
        in << (p.from > c.still ? QStringList{"-ss", n(p.from)} : QStringList()) << (p.to < facts.length - 0.0005 ? QStringList{"-t", n(p.to - p.from)} : QStringList());
        in += Input::of(source);
        ++count;
    }
    if (kept) {
        map << "-map" << "0:a?" << "-c:a" << "copy" << "-copypriorss:a" << "0";
        if (container(source) == whole.to)
            map << "-map" << "0:s?" << "-c:s" << "copy" << "-copypriorss:s" << "0";
    } else if (heard || !film.sound.isEmpty()) {
        const int   voices = !film.sound.isEmpty() ? 1 : std::max(1, facts.count("audio"));
        QStringList parts;
        QStringList inputs;
        for (int v = 0; v < voices; ++v) {
            auto w  = whole;
            w.voice = v;
            auto g  = graphOf(film, known, w, false, true);
            inputs  = g.inputs;
            for (auto& text : g.parts)                         // the names of one track are not those of another
                text.replace(QRegularExpression("\\[(a\\d*|own)\\]"), QStringLiteral("[\\1_%1]").arg(v));
            parts += g.parts;
            map << "-map" << QString(g.audio).replace("]", QStringLiteral("_%1]").arg(v));
        }
        in    = inputs;
        count = int(film.pieces.size()) + (film.sound.isEmpty() ? 0 : 1);
        in << "-filter_complex" << parts.join(';');
        const bool   lossless = voice && (voice->codec == "flac" || voice->codec.startsWith("pcm") || voice->codec == "truehd");
        const int    channels = parts.join(' ').contains("channel_layouts=5.1") ? 6 : 2;
        map += lossless && whole.to == "mkv" ? QStringList{"-c:a", "flac"} : soundAs(whole.to, 100, channels, std::clamp(voice ? voice->bits * 1.25 : 0, 256'000. * channels / 2, 320'000. * channels / 2));
    }
    const int  turn   = (facts.turn + film.turn) % 360;
    const bool boxed  = whole.to == "mp4" || whole.to == "mov";
    // Inputs come before the graph that joins them.
    QStringList graph;
    if (const auto g = in.indexOf("-filter_complex"); g >= 0)
        graph = in.mid(g), in = in.mid(0, g);
    plan.steps << Step{{"ffmpeg", QUIET + in + (turn ? QStringList{"-display_rotation:v:0", QString::number(-turn)} : QStringList()) + QStringList{"-f", "concat", "-safe", "1", "-i", "parts.txt"} + graph + QStringList{"-map", QStringLiteral("%1:v:0").arg(count), "-c:v", "copy"} + map
        + (one ? QStringList{"-map_metadata", "0"} : QStringList()) + QStringList{"-map_chapters", "-1"} + (boxed && facts.ticks > 0 ? QStringList{"-video_track_timescale", QString::number(facts.ticks)} : QStringList()) + QStringList{plan.result}, {}}, "Joining", length, heard && !kept ? 0.4 : 0.2, {}};
    if (boxed) {
        for (qsizetype i = 0; i < kinds.size(); ++i)
            plan.steps << Step{{"ffmpeg", QUIET + QStringList{"-i", kinds[i], "-map", "0:v:0", "-c", "copy", "-frames:v", "1", "-f", "h264", QStringLiteral("head-%1").arg(i)}, {}}, "Joining", 0, 0.005, {}};
        plan.steps << Step{{}, "Joining", 0, 0, [count = kinds.size(), out = plan.result](const QString& folder) -> QString {
            QList<QByteArray> all;
            for (qsizetype i = 0; i < count; ++i)
                if (QFile f(folder + QStringLiteral("/head-%1").arg(i)); f.open(QIODevice::ReadOnly))
                    all += parameters(f.read(1 << 20));
            const auto box = head(all);
            return box.isEmpty() ? "Its parts do not fit together." : behead(folder + '/' + out, box);
        }};
    }
    plan.steps += looks;
    plan.steps << Step{{"ffprobe", QStringList{"-v", "error", "-select_streams", "v:0", "-show_entries", "format=duration", "-of", "csv=p=0", "-o", "length"} + QStringList{plan.result}, {}}, "Comparing it with the source", 0, 0.01, {}};
    plan.steps << Step{{}, "Comparing it with the source", 0, 0, [hashes, length, gap = 1 / std::max(facts.rate, 1.)](const QString& folder) -> QString {
        const auto pictures = [&](const QString& name) {
            QStringList all;
            if (QFile f(folder + '/' + name); f.open(QIODevice::ReadOnly))
                for (const auto& line : f.readAll().split('\n'))
                    if (!line.startsWith('#') && line.contains(','))
                        all << QString::fromLatin1(line.mid(line.lastIndexOf(',') + 1).trimmed());
            return all;
        };
        for (const auto& h : hashes)
            if (const auto was = pictures("was-" + h); was.isEmpty() || was != pictures("is-" + h))
                return "What was copied is not what it was.";
        QFile f(folder + "/length");
        const double is = f.open(QIODevice::ReadOnly) ? f.readAll().trimmed().toDouble() : 0;
        return std::abs(is - length) < std::max(0.06, 1.5 * gap) ? QString() : QStringLiteral("It is %1 s long, not %2 s.").arg(is, 0, 'f', 2).arg(length, 0, 'f', 2);
    }};
    if (whole.codec != "copy")
        plan.instead = std::make_shared<Plan>(Bake::plan(film, known, whole, speed));
    const double pixels = double(facts.coded[0]) * facts.coded[1] * std::max(facts.rate, 1.);
    plan.bytes   = facts.bits / 8 * length;
    plan.seconds = 1.5 + plan.bytes / 250e6 * 2 + c.again * pixels / 2.2e8 + 0.25 * double(looks.size()) + (heard && !kept ? length / 60 : 0);
    plan.how     = c.again > 0 ? QStringLiteral("Every cut is exactly where you put it. Only %1 s around the cuts are encoded again, the rest of the picture is copied.").arg(c.again, 0, 'f', c.again < 10 ? 1 : 0) : "Every cut is exactly where you put it, and no picture is encoded again.";
    if (heard && !kept)
        plan.how += " The sound is joined anew.";
    if (!kept && facts.count("subtitle") > 0)
        plan.how += " Subtitles inside the film are left out.";
    return plan;
}
