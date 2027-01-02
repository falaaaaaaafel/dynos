#include "Fit.hpp"

#include <QFile>
#include <QFileInfo>
#include <cmath>

namespace {
    // Pictures: the quality of a JPEG. Below READABLE letters in a photographed page begin to fall apart, above FINE nobody sees a gain.
    constexpr int    READABLE = 50, FINE = 92;
    constexpr int    LEAST    = 1000;                          // pixels of the longer side: a page is still read on this
    constexpr double SPARE    = 0.95;                          // how far below the guess the next try goes, for a guess is no promise
    constexpr int    TRIES    = 6;

    qint64 sizeOf(const QString& path) { return QFileInfo(path).size(); }

    void jpeg(const QString& in, const QString& out, const QStringList& how, int side, Watch& watch) {
        QStringList a{in + "[0]", "-auto-orient"};
        if (side > 0)
            a << "-resize" << QStringLiteral("%1x%1>").arg(side);
        // Nothing to see through in a JPEG. What the camera wrote is left out: it costs bytes and tells where one was.
        Tools::run({"magick", a + QStringList{"-background", "white", "-alpha", "remove", "+profile", "!icc,*", "+set", "comment"} + how + QStringList{out}}, watch);
    }
    void picture(const QString& in, const QString& out, qint64 most, const QString& name, Watch& watch) {
        const auto quality = [](int q) { return QStringList{"-quality", QString::number(q)}; };
        jpeg(in, out, quality(FINE), 0, watch);
        if (sizeOf(out) <= most)
            return;
        const auto wide = QString::fromLatin1(Tools::run({"magick", {"identify", "-format", "%[fx:max(w,h)]", out}}, watch)).toDouble();
        int        side = int(wide);
        for (int i = 0; i < TRIES; ++i) {
            jpeg(in, out, quality(READABLE), side, watch);
            const auto size = sizeOf(out);
            if (size <= most) {                                // it fits with room left: now the best quality that still does
                const auto better = QFileInfo(out).path() + "/.better.jpg";
                jpeg(in, better, {"-define", QStringLiteral("jpeg:extent=%1B").arg(most)}, side, watch);
                if (const auto s = sizeOf(better); s > size && s <= most && QFile::remove(out))
                    QFile::rename(better, out);
                QFile::remove(better);
                return;
            }
            if (side <= LEAST || i == TRIES - 1)
                break;
            side = qMax(LEAST, int(side * std::sqrt(double(most) / size) * SPARE));
        }
        throw Trouble{QStringLiteral("“%1” does not get below %2 and stay readable. The smallest copy was %3, so none was kept. Choose a larger size, or cut the picture.").arg(name, Fit::label(most), Fit::label(sizeOf(out)))};
    }

    // PDFs: how fine the pictures in it stay (dots per inch), and how hard they are pressed (Ghostscript's QFactor, more is smaller).
    struct Rung { int dots; double press; };
    constexpr Rung RUNGS[] = {{300, 0.15}, {220, 0.25}, {200, 0.4}, {170, 0.55}, {150, 0.76}, {130, 0.9}, {110, 1.1}, {96, 1.3}};
    constexpr int  COUNT   = int(std::size(RUNGS));

    void press(const QString& in, const QString& out, const Rung& rung, Watch& watch) {
        const auto  dots = QString::number(rung.dots), factor = QString::number(rung.press);
        QStringList a{"-q", "-dNOPAUSE", "-dBATCH", "-dSAFER", "-sDEVICE=pdfwrite", "-dCompatibilityLevel=1.6", "-dDetectDuplicateImages=true", "-dPassThroughJPEGImages=false"};
        for (const auto* kind : {"Color", "Gray"})
            a << QStringLiteral("-dDownsample%1Images=true").arg(kind) << QStringLiteral("-d%1ImageDownsampleType=/Bicubic").arg(kind) << QStringLiteral("-d%1ImageDownsampleThreshold=1.0").arg(kind)
              << QStringLiteral("-dAutoFilter%1Images=false").arg(kind) << QStringLiteral("-d%1ImageFilter=/DCTEncode").arg(kind) << QStringLiteral("-d%1ImageResolution=%2").arg(kind, dots);
        a << "-sOutputFile=" + out << "-c"
          << QStringLiteral("<< /ColorImageDict << /QFactor %1 /Blend 1 /HSamples [2 1 1 2] /VSamples [2 1 1 2] >> /GrayImageDict << /QFactor %1 /Blend 1 /HSamples [1 1 1 1] /VSamples [1 1 1 1] >> >> setdistillerparams").arg(factor)
          << "-f" << in;
        Tools::run({"gs", a}, watch);
    }
    void paper(const QString& in, const QString& out, const QString& step, qint64 most, const QString& name, Watch& watch) {
        // The finest rung that fits, by halving. The coarsest is asked first: if that is too large, no other fits.
        const auto at = [&](int i) { return step + QStringLiteral("/%1.pdf").arg(i); };
        press(in, at(COUNT - 1), RUNGS[COUNT - 1], watch);
        if (const auto least = sizeOf(at(COUNT - 1)); least > most || least == 0) {
            QFile::remove(at(COUNT - 1));
            throw least ? Trouble{QStringLiteral("“%1” does not get below %2. The smallest copy was %3, so none was kept. Choose a larger size, or split the PDF.").arg(name, Fit::label(most), Fit::label(least))}
                        : Trouble{QStringLiteral("“%1” cannot be read.").arg(name)};
        }
        int good = COUNT - 1;
        for (int low = 0, high = COUNT - 1; low < high;) {
            const int middle = (low + high) / 2;
            press(in, at(middle), RUNGS[middle], watch);
            if (sizeOf(at(middle)) <= most)
                good = high = middle;
            else
                low = middle + 1;
        }
        if (!QFile::rename(at(good), out))
            throw Trouble{"There is no room for temporary files."};
    }
}

QString Fit::label(qint64 bytes) {
    if (bytes < 1'000'000)
        return QStringLiteral("%1 KB").arg((bytes + 999) / 1000);
    const auto tenths = (bytes + 99'999) / 100'000;
    return tenths % 10 ? QStringLiteral("%1.%2 MB").arg(tenths / 10).arg(tenths % 10) : QStringLiteral("%1 MB").arg(tenths / 10);
}
QStringList Fit::tools(const QString& from) {
    if (from == "pdf")
        return {"gs"};
    return QStringList{"png", "jpg", "webp", "avif", "heic", "tiff", "bmp", "jxl", "psd"}.contains(from) ? QStringList{"magick"} : QStringList();
}
QString Fit::ending(const QString& from) { return from == "pdf" ? QStringLiteral("pdf") : QStringLiteral("jpg"); }

void Fit::make(const QString& from, const QString& in, const QString& out, const QString& step, qint64 most, const QString& name, Watch& watch) {
    if (from == "pdf")
        paper(in, out, step, most, name, watch);
    else
        picture(in, out, most, name, watch);
}
