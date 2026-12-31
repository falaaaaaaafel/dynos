#include "Take.hpp"

#include <QDir>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <algorithm>

namespace {
    const QStringList QUIET{"-nostdin", "-v", "error", "-y"};
    QString text(const QString& path) {
        QFile f(path);
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.read(4096)).trimmed() : QString();
    }
    // A source of PipeWire, with the time at which each sample was heard.
    QStringList pulse(const QString& source) { return {"-thread_queue_size", "1024", "-f", "pulse", "-sample_rate", "48000", "-i", source.isEmpty() ? QStringLiteral("default") : source}; }
    QString     after(double wait) { return wait > 0 ? QString::number(wait, 'f', 2) : QString(); }
}

QList<Take::Device> Take::cameras(const QString& root) {
    QList<Device> all;
    QStringList   seen;
    auto          names = QDir(root).entryList({"video*"}, QDir::Dirs | QDir::NoDotAndDotDot);
    std::sort(names.begin(), names.end(), [](const QString& a, const QString& b) { return a.mid(5).toInt() < b.mid(5).toInt(); });
    for (const auto& name : names) {                           // a camera has several entries: the first gives pictures, the others facts about them
        const auto where = root + '/' + name;
        if (text(where + "/index").toInt() != 0)
            continue;
        auto title = text(where + "/name").section(':', 0, 0).trimmed();
        if (seen.contains(title))
            title += QStringLiteral(" %1").arg(seen.count(title) + 1);
        seen << text(where + "/name").section(':', 0, 0).trimmed();
        all << Device{"/dev/" + name, title.isEmpty() ? name : title};
    }
    return all;
}

Call Take::askSounds() { return {"pactl", {"-f", "json", "list", "sources"}, {}}; }
QList<Take::Device> Take::sounds(const QByteArray& json) {
    QList<Device> all;
    for (const auto& v : QJsonDocument::fromJson(json).array()) {
        const auto s = v.toObject();
        const auto id = s["name"].toString();
        if (id.isEmpty() || id.endsWith(".monitor") || id.startsWith("photon_") || s["properties"].toObject()["device.class"].toString() == "monitor")
            continue;                                          // what comes out of a speaker is no microphone
        all << Device{id, s["description"].toString(id)};
    }
    return all;
}

Take::Shot Take::Shot::fromMap(const QVariantMap& m) {
    Shot s;
    s.kind       = m.value("kind", "screen").toString();
    s.camera     = m["camera"].toString();
    s.microphone = m["microphone"].toString();
    s.system     = m["system"].toBool();
    s.what       = m.value("what", "screen").toString();
    s.output     = m["output"].toString();
    s.address    = m["address"].toString();
    s.region     = m["region"].toRect();
    s.pointer    = m.value("pointer", true).toBool();
    s.mirror     = m["mirror"].toBool();
    s.hardware   = m["hardware"].toBool();
    s.frugal     = m["frugal"].toBool();
    s.lossless   = m["lossless"].toBool();
    s.high       = m["high"].toInt();
    return s;
}

QString Take::ending(const Shot& s) { return s.kind == "sound" ? s.lossless ? QStringLiteral("flac") : QStringLiteral("m4a") : QStringLiteral("mp4"); }

// One program looks at the camera and writes the film: a camera can be opened only once. It gives us small pictures on
// its first output, and the level of the microphone on the second.
Call Take::camera(const Shot& s, const QString& file, double wait) {
    const int   high = s.high > 0 ? s.high : 720, wide = high * 16 / 9;
    QStringList a    = QUIET, graph;
    if (s.hardware && !file.isEmpty())
        a << "-vaapi_device" << "/dev/dri/renderD128";
    a << "-thread_queue_size" << "64" << "-f" << "v4l2" << "-input_format" << "mjpeg" << "-video_size" << QStringLiteral("%1x%2").arg(wide).arg(high) << "-framerate" << "30" << "-i" << s.camera;
    const bool heard = !s.microphone.isEmpty();
    if (heard)
        a += pulse(s.microphone);
    // What is seen is a mirror, if one wants that; the film shows what others see, unless it is mirrored too.
    const auto turn = s.mirror ? QStringLiteral("hflip,") : QString();
    const auto seen = QStringLiteral("scale=%1:%2:force_original_aspect_ratio=increase,crop=%1:%2,format=bgra").arg(SEEN.width()).arg(SEEN.height());
    if (file.isEmpty())
        graph << "[0:v]" + turn + seen + "[seen]";
    else
        graph << "[0:v]" + turn + "split[k][l]" << "[l]" + seen + "[seen]" << "[k]" + (s.hardware ? QStringLiteral("format=nv12,hwupload[film]") : QStringLiteral("format=yuv420p[film]"));
    if (heard) {
        const auto level = QStringLiteral("asetnsamples=2400,astats=metadata=1:reset=1:measure_perchannel=none:measure_overall=Peak_level+RMS_level,ametadata=print:file=pipe\\\\:2,anullsink");
        graph << (file.isEmpty() ? "[1:a]" + level : QStringLiteral("[1:a]aresample=48000:async=1000,asplit[m][n];[n]%1").arg(level));
    }
    a << "-filter_complex" << graph.join(';');
    if (!file.isEmpty()) {
        a << "-map" << "[film]";
        if (heard)
            a << "-map" << "[m]";
        if (const auto w = after(wait); !w.isEmpty())
            a << "-ss" << w;                                   // the countdown runs on the camera's own clock
        a << (s.hardware ? QStringList{"-c:v", "h264_vaapi", "-low_power", s.frugal ? "1" : "0", "-rc_mode", "CQP", "-qp", "22"} : QStringList{"-c:v", "libx264", "-preset", "veryfast", "-crf", "20"}) << "-g" << "60";
        if (heard)
            a << (s.lossless ? QStringList{"-c:a", "flac"} : QStringList{"-c:a", "aac", "-b:a", "192k"});
        a << "-f" << "matroska" << "-flush_packets" << "1" << "-cluster_time_limit" << "1000" << file;
    }
    a << "-map" << "[seen]" << "-f" << "rawvideo" << "-r" << "30" << "pipe:1";
    return {"ffmpeg", a, {}, true, true};
}

Call Take::sound(const Shot& s, const QString& file, double wait) {
    QStringList a = QUIET;
    int         n = 0;
    if (!s.microphone.isEmpty() || !s.system)
        a += pulse(s.microphone), ++n;
    if (s.system)
        a += pulse("@DEFAULT_MONITOR@"), ++n;
    const auto mix = n == 2 ? QStringLiteral("[0:a]aresample=48000:async=1000[x];[1:a]aresample=48000:async=1000[y];[x][y]amix=inputs=2:normalize=0,alimiter=limit=0.98:level=0") : QStringLiteral("[0:a]aresample=48000:async=1000");
    if (file.isEmpty())
        a << "-filter_complex" << mix + "[seen]";
    else {
        a << "-filter_complex" << mix + ",asplit[m][seen]" << "-map" << "[m]";
        if (const auto w = after(wait); !w.isEmpty())
            a << "-ss" << w;
        a << (s.lossless ? QStringList{"-c:a", "flac"} : QStringList{"-c:a", "aac", "-b:a", "256k"}) << "-f" << "matroska" << "-flush_packets" << "1" << "-cluster_time_limit" << "1000" << file;
    }
    a << "-map" << "[seen]" << "-f" << "f32le" << "-ac" << "2" << "-ar" << "48000" << "pipe:1";
    return {"ffmpeg", a, {}, true, true};
}

bool Take::needsWindowRecorder(const Shot& s) { return s.what == "window" || !s.pointer; }

QStringList Take::mixing(const Shot& s) {
    if (s.microphone.isEmpty() || !s.system || needsWindowRecorder(s))
        return {};
    return {"module-null-sink sink_name=photon_mix rate=48000 sink_properties=device.description=Photon",
            "module-loopback source=" + s.microphone + " sink=photon_mix latency_msec=20", "module-loopback source=@DEFAULT_MONITOR@ sink=photon_mix latency_msec=20"};
}
QString Take::sourceOf(const Shot& s) { return s.system ? s.microphone.isEmpty() ? QStringLiteral("@DEFAULT_MONITOR@") : QStringLiteral("photon_mix.monitor") : s.microphone; }

Call Take::screen(const Shot& s, const QString& file, const QString& source, const QString& windowRecorder) {
    if (needsWindowRecorder(s)) {
        // A portal of its own answers it which window or part it is; see the head of that script.
        const auto r      = s.region;
        const auto target = s.what == "window" ? "window:" + QString(s.address).remove("0x") : s.what == "region" ? QStringLiteral("region:%1@%2,%3,%4,%5").arg(s.output).arg(r.x()).arg(r.y()).arg(r.width() & ~1).arg(r.height() & ~1) : "screen:" + s.output;
        QStringList heard;
        if (s.system) heard << "default_output";
        if (!s.microphone.isEmpty()) heard << "default_input";
        return {"bash", {windowRecorder, target, file, heard.join('|'), s.pointer ? "yes" : "no"}, {}, false, true};
    }
    // H.264 as every player takes it: colours of HD video in the range of a television, 60 even pictures a second. By
    // itself wf-recorder names the full range although it is not, which makes the film pale.
    // With the graphics processor the picture goes from the compositor to the encoder without being copied (dmabuf).
    QStringList a{"-f", file, "-r", "60"};
    if (s.hardware)
        a << "-c" << "h264_vaapi" << "-d" << "/dev/dri/renderD128" << "-F" << "scale_vaapi=format=nv12:out_range=limited:out_color_matrix=bt709" << "-p" << "rc_mode=CQP" << "-p" << "qp=20" << "-p" << (s.frugal ? "low_power=1" : "low_power=0");
    else
        a << "-x" << "yuv420p" << "-F" << "scale=in_range=full:out_range=limited:out_color_matrix=bt709,format=yuv420p";
    a << QStringList{"-p", "color_range=tv", "-p", "colorspace=bt709", "-p", "color_primaries=bt709", "-p", "color_trc=bt709"};
    if (s.what == "region") {
        const auto r = s.region;
        a << "-g" << QStringLiteral("%1,%2 %3x%4").arg(r.x()).arg(r.y()).arg(std::max(2, r.width() & ~1)).arg(std::max(2, r.height() & ~1));
    } else if (!s.output.isEmpty())
        a << "-o" << s.output;
    if (!source.isEmpty())
        a << "-C" << "aac" << "--audio=" + source;
    return {"wf-recorder", a, {}, false, true};
}

double Take::level(const QByteArray& line, bool* peak) {
    for (const auto& [name, top] : {std::pair<const char*, bool>{"lavfi.astats.Overall.RMS_level=", false}, {"lavfi.astats.Overall.Peak_level=", true}})
        if (line.startsWith(name)) {
            bool         ok = false;
            const double v  = line.mid(qstrlen(name)).toDouble(&ok);
            *peak           = top;
            return ok && v == v && v > -120 ? std::min(v, 0.) : -120; // "-inf" is silence
        }
    return -999;
}
