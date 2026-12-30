#include "Light.hpp"

#include <QPainter>
#include <algorithm>
#include <cmath>
#include <vector>

Light::Colour Light::of(QRgb p) {
    const double r = qRed(p) / 255., g = qGreen(p) / 255., b = qBlue(p) / 255., y = 0.2126 * r + 0.7152 * g + 0.0722 * b;
    return {y, (b - y) / 1.8556, (r - y) / 1.5748};
}

Light::Counts Light::histogram(const QImage& given) {
    const auto picture = given.convertToFormat(QImage::Format_RGB32);
    Counts     all{};
    for (int y = 0; y < picture.height(); ++y)
        for (auto *p = reinterpret_cast<const QRgb*>(picture.constScanLine(y)), *end = p + picture.width(); p < end; ++p) {
            ++all[0][size_t(qRed(*p))], ++all[1][size_t(qGreen(*p))], ++all[2][size_t(qBlue(*p))];
            ++all[3][size_t(std::lround(of(*p).y * 255))];
        }
    return all;
}

namespace {
    QImage empty(const QSize& size) {
        QImage out(size.expandedTo({1, 1}), QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        return out;
    }
    // Light adds up: red and green together are yellow.
    void shine(QImage& out, const std::vector<std::array<float, 3>>& light, double most) {
        const double scale = 1 / std::log1p(std::max(most, 1.));
        for (int y = 0, i = 0; y < out.height(); ++y) {
            auto* line = reinterpret_cast<QRgb*>(out.scanLine(y));
            for (int x = 0; x < out.width(); ++x, ++i) {
                int v[3];
                for (int c = 0; c < 3; ++c)
                    v[c] = int(std::lround(255 * std::min(1., std::log1p(double(light[size_t(i)][size_t(c)])) * scale)));
                line[x] = qRgba(v[0], v[1], v[2], std::max({v[0], v[1], v[2]}));
            }
        }
    }
}

QImage Light::drawHistogram(const QImage& picture, const QSize& size) {
    auto         out = empty(size);
    const auto   all = histogram(picture);
    double       most = 1;
    for (int c = 0; c < 4; ++c)
        for (int i = 2; i < 254; ++i)                          // black bars and burnt-out skies would flatten the rest
            most = std::max(most, double(all[size_t(c)][size_t(i)]));
    QPainter p(&out);
    p.setRenderHint(QPainter::Antialiasing);
    const double w = out.width(), h = out.height();
    const auto   shape = [&](int c) {
        QPolygonF line{{0, h}};
        for (int i = 0; i < 256; ++i)
            line << QPointF(i / 255. * w, h - (h - 1) * std::min(1., std::log1p(double(all[size_t(c)][size_t(i)])) / std::log1p(most)));
        return line << QPointF(w, h);
    };
    p.setPen(Qt::NoPen);
    p.setBrush(QColor(255, 255, 255, 46));
    p.drawPolygon(shape(3));
    p.setCompositionMode(QPainter::CompositionMode_Plus);
    for (const auto& [c, colour] : {std::pair{0, QColor(255, 69, 58, 120)}, {1, QColor(48, 209, 88, 105)}, {2, QColor(10, 132, 255, 130)}}) {
        p.setBrush(colour);
        p.drawPolygon(shape(c));
    }
    return out;
}

QImage Light::drawWaveform(const QImage& given, const QSize& size, bool parade) {
    auto out = empty(size);
    if (given.isNull())
        return out;
    const auto picture = given.convertToFormat(QImage::Format_RGB32);
    const int  w = out.width(), h = out.height();
    std::vector<std::array<float, 3>> light(size_t(w) * size_t(h));
    double                            most = 0;
    const auto hit = [&](int x, double level, int c) {
        const int  y = std::clamp(int(std::lround((1 - level) * (h - 1))), 0, h - 1);
        auto&      v = light[size_t(y) * size_t(w) + size_t(std::clamp(x, 0, w - 1))];
        for (int i = 0; i < 3; ++i)
            if (c < 0 || c == i)
                most = std::max(most, double(v[size_t(i)] += 1));
    };
    for (int y = 0; y < picture.height(); ++y) {
        const auto* line = reinterpret_cast<const QRgb*>(picture.constScanLine(y));
        for (int x = 0; x < picture.width(); ++x) {
            const double at = (x + 0.5) / picture.width();
            if (parade) {
                const double third = w / 3.;
                hit(int(at * (third - 4)), qRed(line[x]) / 255., 0);
                hit(int(third + at * (third - 4)), qGreen(line[x]) / 255., 1);
                hit(int(2 * third + at * (third - 4)), qBlue(line[x]) / 255., 2);
            } else
                hit(int(at * w), of(line[x]).y, -1);
        }
    }
    shine(out, light, most * 0.5);
    return out;
}

QPointF Light::placeOf(const Colour& c, int size) { return {(0.5 + c.cb * 0.92) * (size - 1), (0.5 - c.cr * 0.92) * (size - 1)}; }

QImage Light::drawVectors(const QImage& given, int size) {
    auto out = empty({size, size});
    if (given.isNull())
        return out;
    const auto                        picture = given.convertToFormat(QImage::Format_RGB32);
    std::vector<std::array<float, 3>> light(size_t(out.width()) * size_t(out.height()));
    double                            most = 0;
    for (int y = 0; y < picture.height(); ++y)
        for (auto *p = reinterpret_cast<const QRgb*>(picture.constScanLine(y)), *end = p + picture.width(); p < end; ++p) {
            const auto at = placeOf(of(*p), size);
            auto&      v  = light[size_t(std::lround(at.y())) * size_t(size) + size_t(std::lround(at.x()))];
            const double top = std::max({qRed(*p), qGreen(*p), qBlue(*p), 1});
            v[0] += float(qRed(*p) / top), v[1] += float(qGreen(*p) / top), v[2] += float(qBlue(*p) / top); // in its own colour
            most = std::max({most, double(v[0]), double(v[1]), double(v[2])});
        }
    shine(out, light, most * 0.25);
    return out;
}

QRect Light::within(const QList<QImage>& pictures) {
    QRect all;
    QSize size;
    for (const auto& given : pictures) {
        if (given.isNull() || (size.isValid() && given.size() != size))
            continue;
        size = given.size();
        const auto picture = given.convertToFormat(QImage::Format_RGB32);
        const int  w = size.width(), h = size.height();
        // A line belongs to a bar if hardly one in a hundred of its pixels is lighter than video black with its noise, or
        // has a colour: pure blue is dark, but it is a part of the picture.
        const auto dark = [&](bool row, int at) {
            int       lit = 0;
            const int n = row ? w : h;
            for (int i = 0; i < n; ++i) {
                const QRgb p = row ? reinterpret_cast<const QRgb*>(picture.constScanLine(at))[i] : reinterpret_cast<const QRgb*>(picture.constScanLine(i))[at];
                lit += 2126 * qRed(p) + 7152 * qGreen(p) + 722 * qBlue(p) > 20 * 10000 || std::max({qRed(p), qGreen(p), qBlue(p)}) > 48;
            }
            return lit * 100 <= n;
        };
        int top = 0, bottom = h, left = 0, right = w;
        while (top < h && dark(true, top)) ++top;
        if (top == h)
            continue;                                          // a black picture says nothing
        while (bottom > top && dark(true, bottom - 1)) --bottom;
        while (left < w && dark(false, left)) ++left;
        while (right > left && dark(false, right - 1)) --right;
        all |= QRect(left, top, right - left, bottom - top);
    }
    if (all.isEmpty() || (all.width() > size.width() * 0.985 && all.height() > size.height() * 0.985))
        return {};
    // Colour is stored for two pixels together: even numbers, a pixel less where it does not fit.
    const int x = (all.x() + 1) & ~1, y = (all.y() + 1) & ~1;
    return {x, y, (all.right() + 1 - x) & ~1, (all.bottom() + 1 - y) & ~1};
}
