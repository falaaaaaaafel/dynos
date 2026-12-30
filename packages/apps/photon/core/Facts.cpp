#include "Facts.hpp"
#include "Media.hpp"

#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPointer>
#include <QRegularExpression>
#include <QSet>
#include <algorithm>
#include <cmath>

namespace {
    double number(const QJsonValue& v) { return v.isString() ? v.toString().toDouble() : v.toDouble(); }
    double fraction(const QJsonValue& v) {                     // "30000/1001", "4:3"
        const auto parts = v.toString().split(QRegularExpression("[/:]"));
        const double a = parts.value(0).toDouble(), b = parts.value(1, "1").toDouble();
        return b != 0 && std::isfinite(a / b) ? a / b : 0;
    }
}

QStringList Input::of(const QString& path) {
    if (Media::isAddress(path))
        return {"-i", path};
    return {"-protocol_whitelist", "file,pipe,crypto,data", "-i", "file:" + path}; // so that no name can look like an option or a protocol
}

const Stream* Facts::first(const char* kind) const {
    for (const auto& s : streams)
        if (s.kind == QLatin1String(kind) && !s.cover)
            return &s;
    return nullptr;
}
int Facts::count(const char* kind) const { return int(std::count_if(streams.begin(), streams.end(), [&](const Stream& s) { return s.kind == QLatin1String(kind) && !s.cover; })); }

Call Facts::call(const QString& path) { return {"ffprobe", QStringList{"-v", "error", "-of", "json", "-show_format", "-show_streams"} + Input::of(path), {}}; }

Facts Facts::parse(const QString& path, const QByteArray& json) {
    Facts      f;
    const auto all = QJsonDocument::fromJson(json).object(), format = all["format"].toObject();
    f.path   = path;
    f.format = format["format_long_name"].toString();
    f.length = std::max(0., number(format["duration"]));
    f.size   = number(format["size"]);
    f.bits   = number(format["bit_rate"]);
    f.begin  = number(format["start_time"]);
    const auto tag = [](const QJsonObject& of, const char* name) {
        const auto tags = of["tags"].toObject();
        for (auto it = tags.begin(); it != tags.end(); ++it)
            if (it.key().compare(QLatin1String(name), Qt::CaseInsensitive) == 0)
                return it.value().toString();
        return QString();
    };
    f.name = tag(format, "title"), f.artist = tag(format, "artist"), f.album = tag(format, "album"), f.made = tag(format, "creation_time");
    QMap<QString, int> count;
    for (const auto& v : all["streams"].toArray()) {
        const auto s = v.toObject();
        Stream     one;
        one.kind       = s["codec_type"].toString();
        one.index      = count[one.kind]++;
        one.codec      = s["codec_name"].toString();
        one.profile    = s["profile"].toString();
        one.language   = tag(s, "language");
        one.title      = tag(s, "title");
        one.layout     = s["channel_layout"].toString();
        one.channels   = s["channels"].toInt();
        one.sampleRate = int(number(s["sample_rate"]));
        one.bits       = number(s["bit_rate"]);
        one.cover      = s["disposition"].toObject()["attached_pic"].toInt() == 1;
        if (one.kind == "video" && !one.cover && !f.first("video")) {
            f.coded[0] = s["width"].toInt(), f.coded[1] = s["height"].toInt();
            for (const auto& side : s["side_data_list"].toArray())
                if (const auto r = side.toObject()["rotation"]; !r.isUndefined())
                    f.turn = ((-int(std::lround(number(r))) % 360) + 360) % 360; // ffprobe counts against the clock
            const double sar = fraction(s["sample_aspect_ratio"]);
            f.wide = int(std::lround(f.coded[0] * (sar > 0 ? sar : 1))), f.high = f.coded[1];
            if (f.turn % 180)
                std::swap(f.wide, f.high);
            f.rate = fraction(s["avg_frame_rate"]);
            if (f.rate <= 0 || f.rate > 1000)
                f.rate = fraction(s["r_frame_rate"]);
            if (f.rate > 1000)
                f.rate = 25;
            f.pixel = s["pix_fmt"].toString(), f.transfer = s["color_transfer"].toString(), f.primaries = s["color_primaries"].toString();
            f.matrix = s["color_space"].toString(), f.range = s["color_range"].toString();
            if (const auto base = s["time_base"].toString(); base.startsWith("1/"))
                f.ticks = base.mid(2).toInt();
            f.delay = s["has_b_frames"].toInt();
            f.interlaced = QStringList{"tt", "bb", "tb", "bt"}.contains(s["field_order"].toString());
            if (f.length <= 0)
                f.length = number(s["duration"]);
        }
        f.streams << one;
    }
    if (f.streams.isEmpty())
        f.trouble = QStringLiteral("“%1” is no film and no sound that can be read.").arg(QFileInfo(path).fileName());
    return f;
}

void Facts::ask(const QString& path, QObject* whose, std::function<void(const Facts&)> then) {
    auto* tool = new Tool(whose);
    QObject::connect(tool, &Tool::done, whose, [tool, path, then = std::move(then)](const QString& trouble) {
        auto f = parse(path, tool->said());
        if (!trouble.isEmpty() && f.streams.isEmpty())
            f.trouble = Tool::path("ffprobe").isEmpty() ? Tool::missing({"ffprobe"}) : f.trouble;
        tool->deleteLater();
        then(f);
    });
    tool->start(call(path));
}

Call Facts::marksNear(const QString& path, double at, double begin) {
    const double from = std::max(0., at - 30);                 // an encoder seldom leaves more than ten seconds between two that stand by themselves
    return {"ffprobe", QStringList{"-v", "error", "-select_streams", "v:0", "-show_entries", "packet=pts_time,dts_time,flags", "-of", "csv=p=0", "-read_intervals", QStringLiteral("%1%%2").arg(QString::number(from + begin, 'f', 3), QString::number(at + 30 + begin, 'f', 3))} + Input::of(path), {}};
}
QList<Mark> Facts::marks(const QByteArray& said, double begin) {
    QList<Mark> all;
    for (const auto& line : said.split('\n')) {
        const auto parts = line.trimmed().split(',');
        if (parts.size() < 3 || parts[2].contains('D'))        // D: it is read, but not shown
            continue;
        bool         shown = false, read = false;
        const double pts = parts[0].toDouble(&shown), dts = parts[1].toDouble(&read);
        if (shown)
            all << Mark{pts - begin, read ? dts - begin : std::nan(""), parts[2].startsWith('K')};
    }
    for (qsizetype i = all.size() - 1; i-- > 0;)               // right after a jump some containers do not know it yet: it is before the next
        if (std::isnan(all[i].dts))
            all[i].dts = all[i + 1].dts - 1e-5;
    for (qsizetype i = 1; i < all.size(); ++i)
        if (std::isnan(all[i].dts))
            all[i].dts = all[i - 1].dts + 1e-5;
    return all;
}
QList<Mark> Facts::joined(QList<Mark> all) {
    std::stable_sort(all.begin(), all.end(), [](const Mark& a, const Mark& b) { return std::isfinite(a.dts) && std::isfinite(b.dts) ? a.dts < b.dts : a.pts < b.pts; });
    QSet<qint64> had;
    QList<Mark>  once;
    for (const auto& m : std::as_const(all))                   // of two that are the same, the earlier one was told and not guessed
        if (const auto us = std::llround(m.pts * 1e6); !had.contains(us))
            had << us, once << m;
    return once;
}
