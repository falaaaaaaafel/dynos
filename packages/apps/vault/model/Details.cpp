#include "Details.hpp"
#include "../core/Archive.hpp"
#include "../core/Files.hpp"
#include "../core/Tools.hpp"
#include "Ink.hpp"
#include "Thumbs.hpp"

#include <QCryptographicHash>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QStringDecoder>
#include <QtConcurrentRun>
#include <cmath>

namespace {
    QVariantMap fact(const QString& label, const QString& value) { return {{"label", label}, {"value", value}}; }
    QString     clock(double seconds) {
        const auto s = std::lround(seconds);
        return s < 3600 ? QStringLiteral("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0')) : QStringLiteral("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'));
    }
    QString readable(const QByteArray& bytes, bool whole) {    // UTF-8, with a mark or without; else as the old programs wrote
        if (const auto mark = QStringConverter::encodingForData(bytes))
            return QStringDecoder(*mark)(bytes);
        // Half a letter at the end is a mistake only if nothing was cut off there.
        QStringDecoder utf8(QStringDecoder::Utf8, whole ? QStringDecoder::Flag::Stateless : QStringDecoder::Flag::Default);
        QString        text = utf8(bytes);
        return utf8.hasError() ? QString::fromLatin1(bytes) : text;
    }
}

Details::Details(QObject* parent) : QObject(parent) {
    m_count.setInterval(150);
    connect(&m_count, &QTimer::timeout, this, [this] {
        m_sizeText = Say::size(m_watch->total) + " in " + Say::count(qMax(0, m_watch->count - 1), "item");
        emit changed();
    });
}
void Details::stop() {
    if (m_watch)
        m_watch->stopped = true;
    m_count.stop();
}
void Details::close() {
    stop();
    m_path.clear();
    m_view = "none";
    m_text.clear();
    m_picture.clear();
    m_inside.clear();
    m_facts.clear();
    m_pages = 0;
    m_busy  = false;
    emit changed();
}

void Details::open(const QString& path, bool dark, bool content) {
    const auto e = Entries::of(path);
    close();
    if (!e)
        return;
    const QFileInfo info(path);
    struct stat     s;
    m_path     = path;
    m_entry    = e->map();
    m_owner    = info.owner();
    m_mode     = Files::look(Files::bytes(path), &s) && !S_ISLNK(s.st_mode) ? int(s.st_mode & 07777) : -1;
    m_sizeText = e->folder ? QString() : Say::size(e->size);
    m_sums.clear();
    m_ratio = 0;
    m_busy  = true;
    m_watch = std::make_shared<Watch>();
    emit changed();
    QtConcurrent::run([e = *e, dark, content, watch = m_watch] {
        try { return learn(e, dark, content, *watch); } catch (const Stopped&) { return Known{}; }
    }).then(this, [this, watch = m_watch](const Known& k) {
        if (watch != m_watch || watch->stopped)
            return;
        m_view     = k.view;
        m_text     = k.text;
        m_picture  = k.picture;
        m_facts    = k.facts;
        m_inside   = k.inside;
        m_coloured = k.coloured;
        m_pages    = k.pages;
        m_ratio    = k.ratio;
        m_busy     = false;
        emit changed();
    });
    if (!e->folder || e->link)
        return;
    m_count.start();
    QtConcurrent::run([path, watch = m_watch] {
        try { Files::measure(Files::bytes(path), *watch); } catch (const Stopped&) {}
    }).then(this, [this, watch = m_watch] {
        if (watch != m_watch || watch->stopped)
            return;
        m_count.stop();
        m_sizeText = Say::size(watch->total) + " in " + Say::count(qMax(0, watch->count - 1), "item");
        emit changed();
    });
}

void Details::add(const QString& sum) {
    const QMap<QString, QCryptographicHash::Algorithm> all{{"MD5", QCryptographicHash::Md5}, {"SHA-1", QCryptographicHash::Sha1}, {"SHA-256", QCryptographicHash::Sha256}};
    if (!all.contains(sum) || !m_watch)
        return;
    m_sums[sum] = "Working it out";
    emit changed();
    QtConcurrent::run([path = m_path, how = all[sum], watch = m_watch]() -> QString {
        QFile              f(path);
        QCryptographicHash hash(how);
        if (!f.open(QIODevice::ReadOnly))
            return "It cannot be read.";
        while (!f.atEnd() && !watch->stopped)
            hash.addData(f.read(1 << 20));
        return QString::fromLatin1(hash.result().toHex());
    }).then(this, [this, sum, watch = m_watch](const QString& result) {
        if (watch != m_watch || watch->stopped)
            return;
        m_sums[sum] = result;
        emit changed();
    });
}

// ---- in the background -------------------------------------------------------------------------------------------------
Details::Known Details::learn(const Entry& e, bool dark, bool content, Watch& watch) {
    Known      k;
    const auto run = [&](const QString& tool, const QStringList& arguments) {
        try { return Tools::run({tool, arguments}, watch); } catch (const Trouble&) { return QByteArray(); }
    };
    if (e.link)
        k.facts << fact("Leads to", QFileInfo(e.path).readSymLink());
    k.picture = Thumbs::url("full", e.path, e.mime, e.modified);
    if (e.folder)
        k.view = "folder";
    else if (e.group == "image") {
        QImageReader reader(e.path);
        const auto   size = reader.transformation() & QImageIOHandler::TransformationRotate90 ? reader.size().transposed() : reader.size();
        k.view = reader.supportsAnimation() && reader.imageCount() != 1 ? "moving" : "image";
        if (size.isValid()) {
            k.facts << fact("Dimensions", QStringLiteral("%1 × %2").arg(size.width()).arg(size.height()));
            k.ratio = double(size.width()) / qMax(1, size.height());
        }
    } else if (e.group == "sound" || e.group == "video") {
        k.view  = e.group;
        k.facts += media(run("ffprobe", {"-v", "error", "-protocol_whitelist", "file,pipe", "-show_format", "-show_streams", "-of", "json", e.path}), &k.ratio);
    } else if (e.mime == "application/pdf") {
        k.view = "pages";
        for (const auto& line : QString::fromUtf8(run("pdfinfo", {e.path})).split('\n')) {
            const auto name = line.section(':', 0, 0), value = line.section(':', 1).trimmed();
            if (name == "Pages")
                k.pages = value.toInt();
            if (name == "Page size")
                if (const auto wide = value.section(' ', 0, 0).toDouble(), high = value.section(' ', 2, 2).toDouble(); high > 0)
                    k.ratio = wide / high;
            if (QStringList{"Title", "Author", "Pages"}.contains(name) && !value.isEmpty())
                k.facts << fact(name, value);
        }
        if (!k.pages)                                          // no poppler, or no readable PDF
            k.view = "none";
    } else if (Archive::is(e.mime) && content) {
        k.view = "archive";
        try { k.inside = Archive::contents(Files::bytes(e.path), watch).mid(0, 2000); } catch (const Trouble&) { k.view = "none"; }
        k.facts << fact("Contains", Say::count(k.inside.size(), "item"));
    } else if (content && (e.group == "text" || e.group == "code" || e.mime == "text/csv" || QMimeDatabase().mimeTypeForName(e.mime).inherits("text/plain"))) {
        QFile f(e.path);
        if (f.open(QIODevice::ReadOnly)) {
            const auto bytes = f.read(200'000);
            k.view     = "text";
            k.text     = readable(bytes, f.atEnd());
            k.coloured = e.group == "code";
            if (k.coloured)
                k.text = Ink::html(k.text.left(60'000), e.mime, dark);
        }
    }
    return k;
}

QVariantList Details::media(const QByteArray& json, double* ratio) {
    const auto   all    = QJsonDocument::fromJson(json).object();
    const auto   format = all["format"].toObject(), tags = format["tags"].toObject();
    QVariantList facts;
    const auto   tag = [&](const char* name) {                 // some write them in capitals
        const auto v = tags[QLatin1String(name)].toString();
        return v.isEmpty() ? tags[QString::fromLatin1(name).toUpper()].toString() : v;
    };
    for (const auto& [name, label] : {std::pair{"title", "Title"}, {"artist", "Artist"}, {"album", "Album"}})
        if (const auto v = tag(name); !v.isEmpty())
            facts << fact(label, v);
    if (const auto s = format["duration"].toString().toDouble(); s > 0)
        facts << fact("Duration", clock(s));
    for (const auto& value : all["streams"].toArray()) {
        const auto s     = value.toObject();
        const auto codec = s["codec_name"].toString().toUpper();
        if (s["codec_type"] == "video" && !s["disposition"].toObject()["attached_pic"].toInt()) {
            const int  wide = s["width"].toInt(), high = s["height"].toInt();
            const auto rate = s["avg_frame_rate"].toString();
            facts << fact("Dimensions", QStringLiteral("%1 × %2").arg(wide).arg(high)) << fact("Video", codec);
            if (const double by = rate.section('/', 1).toDouble(); by > 0 && rate.section('/', 0, 0).toDouble() > 0)
                facts << fact("Frame rate", QString::number(rate.section('/', 0, 0).toDouble() / by, 'g', 4) + " per second");
            if (ratio && high > 0)
                *ratio = double(wide) / high;
        } else if (s["codec_type"] == "audio")
            facts << fact("Sound", QStringLiteral("%1, %2 kHz, %3").arg(codec, QString::number(s["sample_rate"].toString().toDouble() / 1000, 'g', 4), s["channels"].toInt() == 1 ? "mono" : s["channels"].toInt() == 2 ? "stereo" : Say::count(s["channels"].toInt(), "channel")));
    }
    if (const auto rate = format["bit_rate"].toString().toDouble(); rate > 0)
        facts << fact("Bit rate", QString::number(std::lround(rate / 1000)) + " kbit/s");
    return facts;
}
