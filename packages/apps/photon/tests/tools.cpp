// Stands for ffmpeg, ffprobe, wf-recorder, slurp, pactl and hyprctl in the tests: it takes the same arguments and
// answers in the same form, but reads the pretended films of Pretend.hpp. Which one it is, it knows by its name.
// PHOTON_LOG: a file in which every call is written down. PHOTON_SCENERY: a picture for the stills.
#include <QByteArray>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QImage>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QRegularExpression>
#include <QStringList>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <unistd.h>
#include <vector>

namespace {
    volatile std::sig_atomic_t stop = 0;
    QStringList                args;
    QString     after(const char* name) { const auto i = args.indexOf(name); return i < 0 ? QString() : args.value(i + 1); }
    QJsonObject film(QString path) {
        if (path.startsWith("file:")) path = path.mid(5);
        QFile f(path);
        if (!f.open(QIODevice::ReadOnly)) return {};
        auto all = f.readAll();
        if (all.startsWith('\0')) all = all.mid(all.indexOf('{'), all.indexOf('}') - all.indexOf('{') + 1); // boxed() made it
        return QJsonDocument::fromJson(all).object();
    }
    void out(const QByteArray& b) { fwrite(b.constData(), 1, size_t(b.size()), stdout), fflush(stdout); }
    void put(const QString& path, const QByteArray& b) { QFile f(path); if (f.open(QIODevice::WriteOnly)) f.write(b); }
    // Speech and pauses, louder and softer: something that looks like the sound of a film.
    double envelope(double t) { return std::max(0.004, 0.32 * std::pow(std::abs(std::sin(t * 0.21) * std::sin(t * 1.7 + 1) * std::cos(t * 0.057)), 0.6) * (0.55 + 0.45 * std::sin(t * 23) * std::sin(t * 7.3))); }

    int ffprobe() {
        const auto f = film(args.last());
        if (f.isEmpty())
            return fputs("Invalid data found when processing input\n", stderr), 1;
        const double length = f["length"].toDouble(120);
        if (args.contains("length")) return put("length", QByteArray::number(length, 'f', 6)), 0;
        if (args.contains("packet=pts_time,dts_time,flags")) { // I P B B P B B …, one that stands by itself every two seconds
            const auto span = after("-read_intervals").split('%');
            const int  all = int(std::lround(length * 25)), from = std::max(0, int(span[0].toDouble() * 25) / 50 * 50), to = std::min(all, int(span[1].toDouble() * 25));
            for (int i = from; i < to; ++i) {
                const int k = i % 50, shown = std::min(all - 1, k == 0 || k == 49 ? i : k % 3 == 1 ? i + 2 : i - 1);
                out(QByteArray::number(shown / 25., 'f', 6) + ',' + QByteArray::number((i - 1) / 25., 'f', 6) + (k ? ",___\n" : ",K__\n"));
            }
            return 0;
        }
        usleep(useconds_t(f["slow"].toInt() * 1000));          // a large file on a slow disk
        QJsonArray streams;
        if (f["wide"].toInt(1920) > 0)
            streams << QJsonObject{{"codec_type", "video"}, {"codec_name", f["video"].toString("h264")}, {"width", f["wide"].toInt(1920)}, {"height", f["high"].toInt(1080)}, {"avg_frame_rate", QString::number(f["rate"].toDouble(25)) + "/1"}, {"pix_fmt", "yuv420p"}, {"profile", "High"}, {"time_base", "1/12800"}, {"has_b_frames", 1}, {"bit_rate", "8000000"}};
        if (!f["mute"].toBool())
            streams << QJsonObject{{"codec_type", "audio"}, {"codec_name", f["audio"].toString("aac")}, {"channels", 2}, {"sample_rate", "48000"}, {"bit_rate", "192000"}};
        out(QJsonDocument(QJsonObject{{"streams", streams}, {"format", QJsonObject{{"duration", QString::number(length)}, {"size", QString::number(length * 1.02e6, 'f', 0)}, {"bit_rate", "8200000"}, {"format_long_name", "QuickTime / MOV"}}}}).toJson());
        return 0;
    }
    int still() {
        const auto   f = film(after("-i"));
        double       t = after("-ss").toDouble();
        // "keys": a picture stands by itself every so many seconds. The one before the start has a time below zero, and at
        // a constant rate ffmpeg throws that away.
        if (const double keys = f["keys"].toDouble(); keys > 0 && args.contains("nokey"))
            t = (args.contains("passthrough") ? std::floor(t / keys) : std::ceil(t / keys)) * keys;
        static const QRegularExpression scale("scale=trunc\\(dar\\*(\\d+)");
        const auto   m = scale.match(after("-vf"));
        const int    w = f["wide"].toInt(1920), h = f["high"].toInt(1080), high = m.hasMatch() ? m.captured(1).toInt() : h;
        if (f.isEmpty() || t > f["length"].toDouble(120))
            return 1;
        QImage   p(int(double(w) / h * high / 2) * 2, high, QImage::Format_RGB32);
        QPainter painter(&p);
        p.fill(QColor::fromHsv(int(t * 3) % 360, 90, 170));
        if (const auto scenery = QImage(qEnvironmentVariable("PHOTON_SCENERY")); !scenery.isNull()) {
            painter.setRenderHint(QPainter::SmoothPixmapTransform);
            const double part = 0.8, x = 0.1 + 0.1 * std::sin(t / 9), y = 0.1 + 0.05 * std::cos(t / 11);
            painter.drawImage(p.rect(), scenery, QRectF(scenery.width() * x, scenery.height() * y, scenery.width() * part, scenery.width() * part * h / w));
        }
        if (f["bars"].toBool())
            painter.fillRect(0, 0, p.width(), p.height() / 8, Qt::black), painter.fillRect(0, p.height() * 7 / 8, p.width(), p.height() / 8 + 1, Qt::black);
        painter.end();
        QByteArray header(54, '\0');
        const int  row = (p.width() * 3 + 3) / 4 * 4;
        const auto word = [&](int at, qint32 v) { memcpy(header.data() + at, &v, 4); };
        header[0] = 'B', header[1] = 'M', word(2, 54 + row * p.height()), word(10, 54), word(14, 40), word(18, p.width()), word(22, p.height()), header[26] = 1, header[28] = 24;
        QByteArray all = header;
        for (int y = p.height() - 1; y >= 0; --y) {
            QByteArray line(row, '\0');
            for (int x = 0; x < p.width(); ++x) {
                const auto c = p.pixel(x, y);
                line[x * 3] = char(qBlue(c)), line[x * 3 + 1] = char(qGreen(c)), line[x * 3 + 2] = char(qRed(c));
            }
            all += line;
        }
        out(all);
        return 0;
    }
    int listen(const QString& file, bool endless, double length) {
        double t = 0;
        while (!stop && (endless || t < length)) {
            std::vector<float> s(4800);
            for (int i = 0; i < 2400; ++i, t += 1 / 48000.)
                s[size_t(i) * 2] = s[size_t(i) * 2 + 1] = float(envelope(t) * std::sin(t * 2765));
            if (fwrite(s.data(), 4, s.size(), stdout) != s.size())
                break;
            fflush(stdout);
            if (!file.isEmpty())
                put(file, QJsonDocument(QJsonObject{{"length", t}, {"wide", 0}}).toJson());
            if (endless)
                usleep(50000);
        }
        return 0;
    }
    int camera(const QString& file) {
        QImage   p(960, 540, QImage::Format_RGB32);
        const auto scenery = QImage(qEnvironmentVariable("PHOTON_SCENERY"));
        double   t = 0;
        for (; !stop; t += 0.1) {
            p.fill(QColor(90, 100, 110));
            if (!scenery.isNull()) {
                QPainter q(&p);
                q.drawImage(p.rect(), scenery, QRectF(0, 0, scenery.width(), scenery.width() * 9. / 16));
            }
            if (fwrite(p.constBits(), 1, size_t(p.sizeInBytes()), stdout) != size_t(p.sizeInBytes()))
                break;
            fflush(stdout);
            if (args.contains("pulse"))
                fprintf(stderr, "lavfi.astats.Overall.Peak_level=%f\nlavfi.astats.Overall.RMS_level=%f\n", 20 * std::log10(envelope(t)) + 6, 20 * std::log10(envelope(t)));
            if (!file.isEmpty())
                put(file, QJsonDocument(QJsonObject{{"length", t + 0.1}}).toJson());
            usleep(100000);
        }
        return 0;
    }
    QByteArray box(const char* kind, const QByteArray& of) {
        const auto n = quint32(of.size() + 8);
        return QByteArray{} + char(n >> 24) + char(n >> 16) + char(n >> 8) + char(n) + kind + of;
    }
    // As much of an MP4 as is looked into when a film was cut without encoding it.
    QByteArray boxed(const QByteArray& json) {
        return box("ftyp", "isom") + box("free", json) + box("mdat", "pictures") + box("moov", box("mvhd", QByteArray(100, '\0')) + box("trak", box("mdia", box("minf", box("stbl", box("stsd", QByteArray(8, '\0') + box("avc1", QByteArray(78, '\0') + box("avcC", "old") + box("pasp", QByteArray(8, '\0')))) + box("stts", QByteArray(8, '\0')))))));
    }
    int ffmpeg() {
        QString mkv;
        if (const auto i = args.indexOf("matroska"); i >= 0 && args.contains("pulse"))
            for (auto k = i; k < args.size(); ++k)
                if (args[k].endsWith(".mkv")) mkv = args[k];
        if (const auto i = args.indexOf("matroska"); i >= 0 && args.contains("v4l2"))
            for (auto k = i; k < args.size(); ++k)
                if (args[k].endsWith(".mkv")) mkv = args[k];
        if (args.contains("v4l2")) return camera(mkv);
        if (args.contains("bmp")) return still();
        if (args.contains("f32le")) return args.contains("pulse") ? listen(mkv, true, 0) : listen({}, false, film(after("-i"))["length"].toDouble(120));
        if (args.contains("null") && args.contains("lavfi")) return args.contains("hevc_vaapi") ? (fputs("No usable encoding profile found.\n", stderr), 1) : 0;
        if (args.contains("framemd5"))
            return put(args.last(), "#format: frame checksums\n0, 0, 0, 512, 3110400, " + QByteArray(args.last().startsWith("is") && qEnvironmentVariableIsSet("PHOTON_DIFFERS") ? "other" : "same") + "\n"), 0;
        if (args.last().startsWith("head-"))
            return put(args.last(), film(after("-i"))["own"].toBool() ? QByteArray("\0\0\0\1\x67\x64\0\x28\x0e\xac\0\0\0\1\x68\x0e\xeb\0\0\1\x65\x88", 22) : QByteArray("\0\0\0\1\x67\x64\0\x29\xac\0\0\0\1\x68\xee\0\0\1\x65\x88", 20)), 0;
        if (args.join(' ').contains("_vaapi") && qEnvironmentVariableIsSet("PHOTON_NO_CARD"))
            return fputs("Failed to initialise VAAPI connection\n", stderr), 1;
        // Something is made. It "lasts" as long as its pieces say.
        double length = 0, part = -1;
        for (int i = 0; i < args.size(); ++i) {
            if (args[i] == "-t") part = args[i + 1].toDouble();
            if (args[i] == "-i") {
                if (args[i + 1] == "parts.txt") {              // they say how long they are; what they lie beside is not longer
                    QFile  list("parts.txt");
                    double all = 0;
                    if (list.open(QIODevice::ReadOnly))
                        for (const auto& l : list.readAll().split('\n'))
                            all += l.startsWith("duration ") ? l.mid(9).toDouble() : 0;
                    length = all > 0 ? all : 5;
                    continue;
                }
                const auto f = args[i + 1].startsWith("file:") ? film(args[i + 1]) : QJsonObject();
                if (!f.isEmpty()) length += part >= 0 ? part : f["length"].toDouble(120);
                part = -1;
            }
        }
        const int steps = qEnvironmentVariableIntValue("PHOTON_STEPS") > 0 ? qEnvironmentVariableIntValue("PHOTON_STEPS") : 5;
        for (int i = 1; i <= steps; ++i) {
            out("out_time_us=" + QByteArray::number(qint64(length * 1e6 * i / steps)) + "\nprogress=continue\n");
            usleep(30000);
        }
        if (qEnvironmentVariableIsSet("PHOTON_FAILS"))
            return fputs("Error writing trailer: No space left on device\n", stderr), 1;
        auto name = args.last();
        if (args.contains("parts.txt") && args.contains("-map_chapters") && name.endsWith(".mp4"))
            return put(name, boxed(QJsonDocument(QJsonObject{{"length", length}, {"wide", 1920}}).toJson(QJsonDocument::Compact))), 0;
        if (name.endsWith(".ts"))
            return put(name, QJsonDocument(QJsonObject{{"length", length}, {"own", args.contains("libx264")}}).toJson()), 0;
        if (name.contains("%05d"))
            for (int i = 1; i <= 3; ++i) put(QString(name).replace("%05d", QStringLiteral("0000%1").arg(i)), "x");
        else if (name.endsWith(".png") || name.endsWith(".jpg")) {
            QImage p(480, 270, QImage::Format_RGB32);
            p.fill(QColor(100, 120, 140));
            p.save(name);
        } else if (name.endsWith(".srt"))
            put(name, "1\n00:00:01,000 --> 00:00:03,000\nHello\n");
        else if (name != "-")
            put(name, QJsonDocument(QJsonObject{{"length", length}, {"wide", name.endsWith("m4a") || name.endsWith("mp3") || name.endsWith("flac") ? 0 : 1920}}).toJson() + QByteArray(qEnvironmentVariableIntValue("PHOTON_BYTES"), ' '));
        return 0;
    }
    int hyprctl() {
        if (args.contains("monitors"))
            out(R"([{"name":"eDP-1","model":"Color LCD","x":0,"y":0,"width":2560,"height":1600,"scale":2,"focused":true,"activeWorkspace":{"id":1}},{"name":"DP-2","model":"Studio Display","x":1280,"y":0,"width":3840,"height":2160,"scale":2,"activeWorkspace":{"id":4}}])");
        else if (QFile f(QDir::home().filePath("clients.json")); args.contains("clients") && f.open(QIODevice::ReadOnly))
            out(f.readAll().replace("%1", QByteArray::number(getppid()))); // what a test wants to be there
        else if (args.contains("clients"))
            out(QStringLiteral(R"([{"address":"0x5a","mapped":true,"hidden":false,"at":[100,80],"size":[900,600],"workspace":{"id":1},"class":"org.dynos.Vault","title":"Documents","pid":11,"focusHistoryID":2},{"address":"0x5b","mapped":true,"hidden":false,"at":[10,20],"size":[640,360],"workspace":{"id":1},"class":"org.dynos.Photon","title":"Film","pid":%1,"focusHistoryID":0},
                {"address":"0x5c","mapped":true,"hidden":false,"at":[0,0],"size":[800,600],"workspace":{"id":9},"class":"else","title":"On another desktop","pid":12,"focusHistoryID":1}])").arg(getppid()).toUtf8());
        else
            out("ok\n");
        return 0;
    }
}

int main(int argc, char** argv) {
    std::signal(SIGINT, [](int) { stop = 1; });
    for (int i = 1; i < argc; ++i) args << QString::fromLocal8Bit(argv[i]);
    const auto name = QFileInfo(QString::fromLocal8Bit(argv[0])).fileName();
    if (QFile log(qEnvironmentVariable("PHOTON_LOG")); !log.fileName().isEmpty() && log.open(QIODevice::Append))
        log.write((name + ' ' + args.join(' ') + '\n').toUtf8());
    if (name == "ffprobe") return ffprobe();
    if (name == "ffmpeg") return ffmpeg();
    if (name == "dynos-render") {
        if (qEnvironmentVariableIsSet("PHOTON_NO_RENDER"))
            return fputs("dynos-render: No way of encoding reaches this quality.\n", stderr), 1;
        if (!args.contains("--"))
            args.insert(args.size() - 2, "-i"), args[args.size() - 2].prepend("file:");
        return ffmpeg();
    }
    if (name == "hyprctl") return hyprctl();
    if (name == "slurp") return out(args.contains("-r") ? "0x5a" : "100 120 641 361 eDP-1"), 0;
    if (name == "pactl") {
        out(args.contains("list") ? R"([{"name":"alsa_input.mic","description":"Built-in Microphone","properties":{}},{"name":"usb.mic","description":"USB Microphone","properties":{}},{"name":"alsa_output.monitor","description":"Monitor","properties":{"device.class":"monitor"}}])" : "536870\n");
        return 0;
    }
    if (name == "wf-recorder" || name == "bash") {
        if (args.contains("h264_vaapi") && qEnvironmentVariableIsSet("PHOTON_NO_CARD"))
            return fputs("Failed to create hw frames context\n", stderr), 1;
        const auto file = name == "bash" ? args.value(2) : after("-f");
        for (double t = 0; !stop; t += 0.05)
            put(file, QJsonDocument(QJsonObject{{"length", t + 0.05}}).toJson()), usleep(50000);
        return 0;
    }
    return 2;
}
