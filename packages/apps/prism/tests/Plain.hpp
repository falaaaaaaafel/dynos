// The formulas of light once more, one pixel after another with double precision and no tables: slow, and what the quick ones are measured by.
#pragma once
#include "core/Colour.hpp"
#include "core/Develop.hpp"

#include <QRgba64>
#include <cmath>
#include <vector>

namespace Plain {
    struct Pixel { double r, g, b, a; };                       // encoded, 0..1
    inline std::vector<Pixel> open(const QImage& i) {
        const auto          deep = i.convertToFormat(QImage::Format_RGBA64);
        std::vector<Pixel>  all;
        for (int y = 0; y < deep.height(); ++y)
            for (int x = 0; x < deep.width(); ++x) { const auto p = reinterpret_cast<const QRgba64*>(deep.constScanLine(y))[x]; all.push_back({p.red() / 65535., p.green() / 65535., p.blue() / 65535., p.alpha() / 65535.}); }
        return all;
    }
    inline std::vector<Pixel> lit(const QImage& from, const Develop::Light& l) {
        auto      all = open(from);
        const int w = from.width(), h = from.height();
        if (l.sharpness > 0) {
            const double        sigma = Develop::softness(from.size());
            const int           reach = int(std::ceil(3 * sigma));
            const auto          grey  = [&](int x, int y) { const auto& p = all[size_t(std::clamp(y, 0, h - 1) * w + std::clamp(x, 0, w - 1))]; return 0.299 * p.r + 0.587 * p.g + 0.114 * p.b; };
            std::vector<double> more;
            for (int y = 0; y < h; ++y)
                for (int x = 0; x < w; ++x) {
                    double sum = 0, all_ = 0;
                    for (int j = -reach; j <= reach; ++j)
                        for (int i = -reach; i <= reach; ++i) { const double k = std::exp(-(i * i + j * j) / (2 * sigma * sigma)); sum += k * grey(x + i, y + j); all_ += k; }
                    const double e = grey(x, y) - sum / all_;
                    more.push_back(std::clamp(std::clamp(std::copysign(std::max(0., std::abs(e) - 1 / 255.), e), -0.25, 0.25) * l.sharpness * 1.6, -0.235, 0.235));
                }
            for (size_t i = 0; i < all.size(); ++i) for (auto* c : {&all[i].r, &all[i].g, &all[i].b}) *c = std::clamp(*c + more[i], 0., 1.);
        }
        const double mired = 1e6 / 6504 + (l.warmth > 0 ? -l.warmth * 85 : -l.warmth * 170);
        const auto   m     = Colour::balance(1e6 / mired, l.tint);
        const auto   white = Colour::times(m, {1, 1, 1});
        const double even  = l.warmth != 0 || l.tint != 0 ? 0.2126 * white[0] + 0.7152 * white[1] + 0.0722 * white[2] : 0;
        for (auto& p : all) {
            std::array<double, 3> c{Colour::linear(p.r), Colour::linear(p.g), Colour::linear(p.b)};
            if (even > 0) { c = Colour::times(m, {c[0], c[1], c[2]}); for (auto& v : c) v = std::max(0., v / even); }
            double       y = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
            const double k = y > 1e-9 ? Colour::linear(Develop::tone(l, Colour::encoded(std::min(1., y)))) / y : 0;
            for (auto& v : c) v *= k;
            y *= k;
            for (auto& v : c) v = y + (v - y) * (l.saturation < 0 ? 1 + l.saturation : 1 + 1.4 * l.saturation);
            const double old[3] = {1.317, 0.960, 0.463};
            for (size_t i = 0; i < 3; ++i) c[i] += (y * old[i] - c[i]) * l.sepia;
            const double most = std::max({c[0], c[1], c[2]}), least = std::min({c[0], c[1], c[2]});
            double       keep = 1;
            if (most > 1 && most > y) keep = std::min(keep, std::max(0., (1 - y) / (most - y)));
            if (least < 0 && y > least) keep = std::min(keep, y / (y - least));
            p.r = Colour::encoded(std::clamp(y + (c[0] - y) * keep, 0., 1.));
            p.g = Colour::encoded(std::clamp(y + (c[1] - y) * keep, 0., 1.));
            p.b = Colour::encoded(std::clamp(y + (c[2] - y) * keep, 0., 1.));
        }
        return all;
    }
    // Structural similarity (Wang et al. 2004) of the brightness, in windows of 8 × 8: 1 is the same.
    inline double ssim(const std::vector<Pixel>& a, const std::vector<Pixel>& b, int w, int h) {
        const auto   grey = [](const Pixel& p) { return 0.299 * p.r + 0.587 * p.g + 0.114 * p.b; };
        const double c1 = 0.01 * 0.01, c2 = 0.03 * 0.03;
        double       sum = 0;
        int          n   = 0;
        for (int y = 0; y + 8 <= h; y += 4)
            for (int x = 0; x + 8 <= w; x += 4) {
                double ma = 0, mb = 0, aa = 0, bb = 0, ab = 0;
                for (int j = 0; j < 8; ++j)
                    for (int i = 0; i < 8; ++i) { const auto at = size_t((y + j) * w + x + i); const double p = grey(a[at]), q = grey(b[at]); ma += p; mb += q; aa += p * p; bb += q * q; ab += p * q; }
                ma /= 64; mb /= 64;
                const double va = aa / 64 - ma * ma, vb = bb / 64 - mb * mb, v = ab / 64 - ma * mb;
                sum += (2 * ma * mb + c1) * (2 * v + c2) / ((ma * ma + mb * mb + c1) * (va + vb + c2));
                ++n;
            }
        return n ? sum / n : 1;
    }
    inline double worst(const std::vector<Pixel>& a, const std::vector<Pixel>& b) { // in steps of eight bits
        double most = 0;
        for (size_t i = 0; i < a.size(); ++i) most = std::max({most, std::abs(a[i].r - b[i].r), std::abs(a[i].g - b[i].g), std::abs(a[i].b - b[i].b)});
        return most * 255;
    }
    inline QImage scene(int w, int h, bool deep = false) {     // a sky, edges, small things and strong colours: something of all that goes wrong
        QImage i(w, h, deep ? QImage::Format_RGBX64 : QImage::Format_RGB32);
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                const double u = double(x) / w, v = double(y) / h, t = std::sin(x * 0.21) * std::sin(y * 0.17);
                double       r = 0.3 + 0.6 * u, g = 0.45 + 0.4 * v, b = 0.9 - 0.5 * v;
                if (v > 0.6) { r = 0.25 + 0.2 * t; g = 0.35 + 0.25 * t; b = 0.12 + 0.1 * t; }
                if (std::hypot(u - 0.7, v - 0.3) < 0.12) { r = 0.98; g = 0.72 - 0.5 * v; b = 0.1; }
                if (std::hypot(u - 0.25, v - 0.7) < 0.15) { r = 0.05 + 0.1 * u; g = 0.05; b = 0.07; }
                if ((x / 6 + y / 6) % 2 && u > 0.8 && v > 0.75) r = g = b = 1;
                if (deep) reinterpret_cast<QRgba64*>(i.scanLine(y))[x] = QRgba64::fromRgba64(quint16(std::clamp(r, 0., 1.) * 65535), quint16(std::clamp(g, 0., 1.) * 65535), quint16(std::clamp(b, 0., 1.) * 65535), 65535);
                else reinterpret_cast<QRgb*>(i.scanLine(y))[x] = qRgb(int(std::clamp(r, 0., 1.) * 255), int(std::clamp(g, 0., 1.) * 255), int(std::clamp(b, 0., 1.) * 255));
            }
        return i;
    }
    inline QList<Develop::Light> lights() {
        QList<Develop::Light> all;
        for (const QVariantMap& m : {QVariantMap{{"exposure", 1.3}}, {{"exposure", -1.1}, {"contrast", 0.5}}, {{"contrast", -0.6}, {"saturation", 0.8}}, {{"highlights", -0.8}, {"shadows", 0.9}}, {{"black", 0.12}, {"white", 0.85}, {"middle", 1.4}},
                                     {{"warmth", 0.7}, {"tint", -0.4}}, {{"warmth", -0.8}, {"saturation", -0.5}}, {{"sepia", 1.}}, {{"sharpness", 1.}}, {{"sharpness", 0.6}, {"exposure", 0.5}, {"contrast", 0.3}, {"saturation", 0.4}, {"warmth", 0.2}}})
            all << Develop::Light::read(m);
        return all;
    }
}
