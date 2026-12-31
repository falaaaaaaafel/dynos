#include "Picture.hpp"
#include "Exif.hpp"

#include <QBuffer>
#include <QColorSpace>
#include <QFile>
#include <QFileInfo>
#include <QImageReader>
#include <QImageWriter>
#include <QPainter>
#include <algorithm>
#include <cmath>
#include <mutex>

namespace {
    void once() {
        static std::once_flag done;
        std::call_once(done, [] { QImageReader::setAllocationLimit(1024); }); // MB: 250 million pixels; more would leave this computer without memory
    }
    QByteArray hint(const QByteArray& first, const QString& name) { // formats without a mark at their beginning go by their name
        const auto end = QFileInfo(name).suffix().toLower().toLatin1();
        if (end == "svgz" || end == "svg") return "svg";
        return first.startsWith(QByteArray(2, 0)) || first.isEmpty() || end == "tga" || end == "raw" ? end : QByteArray();
    }
    struct Open {
        QBuffer      buffer;
        QImageReader reader;
        Open(const QByteArray& b, const QString& name) {
            buffer.setData(b);
            buffer.open(QIODevice::ReadOnly);
            begin(&buffer, name);
        }
        Open(QIODevice* file, const QString& name) { begin(file, name); }
        void begin(QIODevice* from, const QString& name) {
            once();
            const auto first = from->peek(16);
            reader.setDevice(from);
            reader.setDecideFormatFromContent(true);
            reader.setAutoTransform(true);
            if (!reader.canRead())
                if (const auto h = hint(first, name); !h.isEmpty()) {
                    from->seek(0);
                    reader.setDevice(from);
                    reader.setDecideFormatFromContent(false);
                    reader.setFormat(h);
                }
        }
    };
    constexpr int VECTOR = 2400;                               // pixels along the longer side of a drawing that has none
}

namespace {
Picture::Info told(Open& o) {
    Picture::Info i;
    if (!o.reader.canRead())
        return i;
    i.format = QString::fromLatin1(o.reader.format());
    i.size   = o.reader.size();
    if (i.size.isValid() && o.reader.transformation() & QImageIOHandler::TransformationRotate90)
        i.size.transpose();
    i.vector = i.format.startsWith("svg");
    if (i.vector && i.size.isValid() && std::max(i.size.width(), i.size.height()) < VECTOR)
        i.size = (QSizeF(i.size) * VECTOR / std::max(i.size.width(), i.size.height())).toSize().expandedTo({1, 1});
    const auto depth = o.reader.imageFormat();
    i.clear  = i.vector || depth == QImage::Format_ARGB32 || depth == QImage::Format_ARGB32_Premultiplied || depth == QImage::Format_RGBA64 || depth == QImage::Format_RGBA8888;
    i.depth  = depth == QImage::Format_RGBA64 || depth == QImage::Format_RGBX64 || depth == QImage::Format_Grayscale16 || depth == QImage::Format_RGBA64_Premultiplied ? 16 : 8;
    i.plain  = i.format == "jpeg" && depth == QImage::Format_RGB32 && o.reader.transformation() == QImageIOHandler::TransformationNone;
    i.moving = o.reader.supportsAnimation();
    i.frames = std::max(1, o.reader.imageCount());
    i.moving = i.moving && i.frames > 1;
    return i;
}
    // In sRGB, and laid out as everything here expects it. Handed over, not shared: or its colours would be set on a copy of it.
    QImage usual(QImage image, bool deep) {
        if (image.colorSpace().isValid() && image.colorSpace() != QColorSpace(QColorSpace::SRgb)) {
            const int x = image.dotsPerMeterX(), y = image.dotsPerMeterY();
            if (const auto same = image.convertedToColorSpace(QColorSpace::SRgb); !same.isNull())
                image = same;
            image.setDotsPerMeterX(x);
            image.setDotsPerMeterY(y);
        }
        deep = deep && (image.depth() >= 64 || image.format() == QImage::Format_Grayscale16);
        const auto want = image.hasAlphaChannel() ? (deep ? QImage::Format_RGBA64 : QImage::Format_ARGB32) : deep ? QImage::Format_RGBX64 : QImage::Format_RGB32;
        if (image.format() != want)
            image = image.convertToFormat(want);
        image.setColorSpace(QColorSpace::SRgb);
        return image;
    }
}
Picture::Info Picture::look(const QByteArray& b, const QString& name) {
    Open o(b, name);
    return told(o);
}
Picture::Info Picture::look(const QString& path) {
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    Open o(&f, path);
    return told(o);
}

QImage Picture::read(const QByteArray& b, const QString& name, Info* info, int frame, const QSize& most, bool deep) {
    if (info)
        *info = look(b, name);
    Open o(b, name);
    if (frame > 0)
        for (int i = 0; i < frame && !o.reader.jumpToImage(frame); ++i) // a GIF only goes on, it does not jump
            if (o.reader.read().isNull())
                return {};
    if (const auto s = o.reader.size(); s.isValid()) {
        const bool turned = o.reader.transformation() & QImageIOHandler::TransformationRotate90;
        QSizeF     to     = s;
        if (o.reader.format().startsWith("svg") && std::max(s.width(), s.height()) < VECTOR)
            to = QSizeF(s) * VECTOR / std::max(1, std::max(s.width(), s.height()));
        if (most.isValid() && (to.width() > most.width() || to.height() > most.height())) {
            // A half or a quarter of it is made just as asked for, which a JPEG can be unpacked to at once.
            const QSizeF fit = turned ? most.transposed() : most;
            to = std::abs(to.width() / fit.width() / (to.height() / fit.height()) - 1) < 0.01 ? fit : to.scaled(fit, Qt::KeepAspectRatio);
        }
        if (to != QSizeF(s))
            o.reader.setScaledSize(to.toSize().expandedTo({1, 1}));
    }
    auto image = o.reader.read();
    if (image.isNull())
        return image;
    if (info) {
        info->size = image.size();
        info->clear = image.hasAlphaChannel();
        info->profile = image.colorSpace().isValid() ? image.colorSpace().description() : QString();
        // 96 is what Qt says when a file says nothing.
        const double dpi = image.dotsPerMeterX() * 0.0254;
        info->dpi        = o.reader.format() == "svg" || std::abs(dpi - 96) < 1 ? 0 : std::round(dpi * 10) / 10;
    }
    return usual(std::move(image), deep);
}
QImage Picture::lines(const QByteArray& b, const QRect& part) {
    Open o(b, "a.jpg");
    o.reader.setClipRect(part);
    auto image = o.reader.read();
    return image.size() == part.size() ? usual(std::move(image), false) : QImage();
}

QList<Picture::Frame> Picture::frames(const QByteArray& b, int most, qint64 bytesMost) {
    QList<Frame> all;
    Open         o(b, {});
    qint64       sum = 0;
    while (all.size() < most && sum < bytesMost && o.reader.canRead()) {
        const auto image = o.reader.read();
        if (image.isNull())
            break;
        sum += image.sizeInBytes();
        all << Frame{image.convertToFormat(QImage::Format_ARGB32_Premultiplied), std::max(20, o.reader.nextImageDelay() > 0 ? o.reader.nextImageDelay() : 100)};
    }
    return all;
}

QList<Picture::Format> Picture::formats() {
    once();
    static const QList<Format> known{{"jpeg", "JPEG", "jpg", true, false}, {"png", "PNG", "png", false, true}, {"heif", "HEIC", "heic", true, true}, {"heic", "HEIC", "heic", true, true}, {"avif", "AVIF", "avif", true, true}, {"webp", "WebP", "webp", true, true}, {"jxl", "JPEG XL", "jxl", true, true}, {"tiff", "TIFF", "tiff", false, true}, {"bmp", "BMP", "bmp", false, false}, {"ico", "Icon", "ico", false, true}};
    const auto    can = QImageWriter::supportedImageFormats();
    QList<Format> all;
    for (const auto& f : known)
        if (can.contains(f.id.toLatin1()) && std::none_of(all.begin(), all.end(), [&](const Format& have) { return have.name == f.name; }))
            all << f;
    return all;
}

QByteArray Picture::write(const QImage& given, const QString& format, int quality, const QByteArray& exif) {
    const auto all = formats();
    const auto f   = std::find_if(all.begin(), all.end(), [&](const Format& k) { return k.id == format; });
    if (f == all.end() || given.isNull())
        return {};
    auto image = given;
    if (!f->clear && image.hasAlphaChannel()) {                // on white, as on paper
        QImage paper(image.size(), image.depth() >= 64 ? QImage::Format_RGBX64 : QImage::Format_RGB32);
        paper.fill(Qt::white);
        paper.setDotsPerMeterX(image.dotsPerMeterX());
        paper.setDotsPerMeterY(image.dotsPerMeterY());
        QPainter(&paper).drawImage(0, 0, image);
        image = paper;
    }
    if (image.depth() >= 64 && format != "png" && format != "tiff" && format != "jxl" && format != "avif" && format != "heif" && format != "heic")
        image = image.convertToFormat(image.hasAlphaChannel() ? QImage::Format_ARGB32 : QImage::Format_RGB32);
    if (format == "ico" && (image.width() > 256 || image.height() > 256))
        image = image.scaled(256, 256, Qt::KeepAspectRatio, Qt::SmoothTransformation);
    if (image.colorSpace() != QColorSpace(QColorSpace::SRgb))  // it would be copied for that
        image.setColorSpace(QColorSpace::SRgb);
    QByteArray   out;
    QBuffer      buffer(&out);
    buffer.open(QIODevice::WriteOnly);
    QImageWriter w(&buffer, format.toLatin1());
    if (f->quality)
        w.setQuality(std::clamp(quality, 1, 100));
    if (format == "jpeg") {
        // A twentieth smaller each, and as good; but either holds all of the picture once more.
        const bool small = qint64(image.width()) * image.height() < 30'000'000;
        w.setOptimizedWrite(small);
        w.setProgressiveScanWrite(small);
    }
    if (format == "tiff")
        w.setCompression(1);                                   // LZW
    if (!w.write(image))
        return {};
    return exif.isEmpty() ? out : Exif::with(out, exif, image.width(), image.height());
}

QStringList Picture::endings() {
    once();
    static const auto all = [] {
        QStringList e;
        for (const auto& f : QImageReader::supportedImageFormats())
            e << QString::fromLatin1(f).toLower();
        // What Qt also calls formats, but nobody means by a picture.
        for (const auto* no : {"pdf", "eps", "epsf", "epsi", "ani", "cur", "icns"})
            e.removeAll(QLatin1String(no));
        e.removeDuplicates();
        return e;
    }();
    return all;
}
bool Picture::isPicture(const QString& path) { return endings().contains(QFileInfo(path).suffix().toLower()); }
