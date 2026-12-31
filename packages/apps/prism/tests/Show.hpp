// Things to look at for the pictures: a landscape and an article, both made here.
#pragma once
#include <QBuffer>
#include <QImage>
#include <QPainter>
#include <QPainterPath>
#include <QPdfWriter>
#include <QTextDocument>
#include <cmath>

namespace Show {
    inline double hash(int x, int s) { quint32 h = quint32(x) * 374761393u + quint32(s) * 668265263u; h = (h ^ h >> 13) * 1274126177u; return double((h ^ h >> 16) & 0xffff) / 65535; }
    inline double wave(double x, int s) {                      // sums of octaves, as mountains are
        double sum = 0, size = 1;
        for (int o = 0; o < 7; ++o, size *= 0.5, x *= 2.03) {
            const int    i = int(std::floor(x));
            const double f = x - i, t = f * f * (3 - 2 * f);
            sum += size * ((1 - t) * hash(i, s + o * 17) + t * hash(i + 1, s + o * 17));
        }
        return sum / 2;
    }
    inline QImage hills(int w, int h, int seed = 3) {          // ridges behind each other: the further away, the more of the sky's light is before them
        QImage   all(w, h, QImage::Format_RGB32);
        QPainter p(&all);
        p.setRenderHint(QPainter::Antialiasing);
        QLinearGradient sky(0, 0, 0, h * 0.7);
        sky.setColorAt(0, QColor("#7fa3c4"));
        sky.setColorAt(0.55, QColor("#d9cdb8"));
        sky.setColorAt(1, QColor("#f1c79a"));
        p.fillRect(all.rect(), sky);
        QRadialGradient sun(QPointF(w * 0.68, h * 0.4), w * 0.34);
        sun.setColorAt(0, QColor(255, 246, 224, 255));
        sun.setColorAt(0.06, QColor(255, 240, 208, 235));
        sun.setColorAt(0.12, QColor(255, 226, 178, 110));
        sun.setColorAt(1, QColor(255, 214, 160, 0));
        p.fillRect(all.rect(), sun);
        const QColor far("#d8b795"), near("#1f2f2e");
        for (int k = 0; k < 6; ++k) {
            const double  t = k / 5., base = h * (0.44 + 0.105 * k), tall = h * (0.12 + 0.05 * k);
            const auto    mix = [&](double a, double b) { return int(a + (b - a) * std::pow(t, 0.75)); };
            QPainterPath  ridge(QPointF(0, h));
            for (int x = 0; x <= w; x += 2) ridge.lineTo(x, base + tall * (0.5 - wave(x * (2.2 + k * 0.9) / w + k * 9.7, seed + k * 101)));
            ridge.lineTo(w, h);
            QLinearGradient deep(0, base - tall * 0.5, 0, base + h * 0.3);
            const QColor    c(mix(far.red(), near.red()), mix(far.green(), near.green()), mix(far.blue(), near.blue()));
            deep.setColorAt(0, c);
            deep.setColorAt(1, c.lighter(k < 5 ? 122 : 100));
            p.fillPath(ridge, deep);
        }
        p.end();
        quint32 r = 1;                                         // the grain of a film
        for (int y = 0; y < h; ++y) for (auto *c = reinterpret_cast<QRgb*>(all.scanLine(y)), *end = c + w; c < end; ++c) { r = r * 1664525 + 1013904223; const int n = int(r >> 29) - 3; *c = qRgb(std::clamp(qRed(*c) + n, 0, 255), std::clamp(qGreen(*c) + n, 0, 255), std::clamp(qBlue(*c) + n, 0, 255)); }
        return all;
    }
    inline QByteArray article() {
        QByteArray b;
        QBuffer    to(&b);
        to.open(QIODevice::WriteOnly);
        QPdfWriter pdf(&to);
        pdf.setPageSize(QPageSize(QPageSize::A4));
        pdf.setPageMargins(QMarginsF(0, 0, 0, 0));
        pdf.setResolution(72 * 8);
        pdf.setTitle("On the Refraction of Light");
        QPainter p(&pdf);
        p.scale(8, 8);
        const QFont serif("Times New Roman");
        const auto  text = [&](double x, double y, double w, const QString& html) {
            QTextDocument d;
            auto          f = serif;
            f.setPixelSize(11);
            d.setDefaultFont(f);
            d.setDocumentMargin(0);
            d.setTextWidth(w);
            d.setHtml("<style>p,h2{color:#111}p{margin:0 0 7px 0;line-height:135%}h2{font-size:15px;margin:10px 0 6px 0}</style><div align='justify'>" + html + "</div>");
            p.save();
            p.translate(x, y);
            d.drawContents(&p);
            p.restore();
            return y + d.size().height();
        };
        const auto figure = [&](double x, double y, double n) { // a ray at the border of two media, by Snell's law
            p.save();
            p.translate(x, y);
            p.fillRect(QRectF(0, 75, 235, 75), QColor("#dbe7ec"));
            p.setRenderHint(QPainter::Antialiasing);
            p.setPen(QPen(QColor("#333"), 0.7));
            p.drawLine(QPointF(0, 75), QPointF(235, 75));
            p.setPen(QPen(QColor("#777"), 0.6, Qt::DashLine));
            p.drawLine(QPointF(117, 6), QPointF(117, 146));
            for (const double deg : {25., 45., 65.}) {
                const double a = deg * M_PI / 180, b_ = std::asin(std::sin(a) / n);
                p.setPen(QPen(QColor(deg == 45 ? "#c8372d" : "#444"), deg == 45 ? 1.6 : 0.8));
                p.drawLine(QPointF(117 - 68 * std::tan(a) * std::min(1., 1.6 / std::tan(a) / 1.2), 75 - 68 * std::min(1., 1.6 / std::tan(a) / 1.2)), QPointF(117, 75));
                p.drawLine(QPointF(117, 75), QPointF(117 + 68 * std::tan(b_), 143));
            }
            p.restore();
        };
        const QString one = "<p>When a ray of light passes from one medium into another it changes its direction. The sine of the angle of incidence stands in a fixed ratio to the sine of the angle of refraction, and this ratio depends on nothing but the two media and the colour of the light.</p>"
                            "<p>Fermat drew the law from a single thought: of all the ways from one point to another, light takes the one that needs the least time. In glass it is slower than in air, so it shortens the way that it has to go there.</p>",
                      two = "<p>The index of refraction is not the same for all colours. In crown glass it is 1.514 for red light and 1.528 for violet. A prism therefore spreads white light into a fan, and the fan is the wider the more strongly the index changes with the wavelength.</p>"
                            "<p>Beyond a certain angle no light leaves the denser medium at all. It is reflected without loss, which is what guides it through the fibres that carry our letters under the sea.</p>";
        for (int page = 1; page <= 4; ++page) {
            if (page > 1) pdf.newPage();
            double y = 64;
            if (page == 1) {
                auto f = serif;
                f.setPixelSize(27);
                p.setFont(f);
                p.setPen(Qt::black);
                p.drawText(QRectF(60, 58, 475, 40), Qt::AlignHCenter, "On the Refraction of Light");
                f.setPixelSize(12);
                f.setItalic(true);
                p.setFont(f);
                p.drawText(QRectF(60, 98, 475, 20), Qt::AlignHCenter, "Notes for the course on optics, second edition");
                y = 140;
            }
            const double left = text(60, y, 225, (page == 1 ? "<h2>1. The law of sines</h2>" : "<h2>" + QString::number(page) + ". Measurements</h2>") + one + two);
            figure(60, left + 12, page == 2 ? 1.33 : 1.52);
            text(60, left + 170, 225, "<p><i>Figure " + QString::number(page) + ".</i> Three rays at the border of air and " + (page == 2 ? "water" : "glass") + ". The red one falls at 45 degrees.</p>" + one);
            const double right = text(310, y, 225, "<h2>Dispersion</h2>" + two + one);
            text(310, right, 225, "<h2>Least deviation</h2>" + two + one);
            auto f = serif;
            f.setPixelSize(10);
            p.setFont(f);
            p.drawText(QRectF(60, 800, 475, 16), Qt::AlignHCenter, QString::number(page));
        }
        p.end();
        return b;
    }
}
