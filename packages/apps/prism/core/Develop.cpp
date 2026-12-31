#include "Develop.hpp"
#include "Colour.hpp"

#include <QColorSpace>
#include <QPainter>
#include <QThread>
#include <QTransform>
#include <algorithm>
#include <cmath>
#include <queue>
#include <thread>
#include <vector>

namespace {
    using Develop::Light;
    using Develop::Stop;

    const std::array<float, 256>& bright() {                   // sRGB's curve for eight bits
        static const auto all = [] { std::array<float, 256> t{}; for (int i = 0; i < 256; ++i) t[size_t(i)] = float(Colour::linear(i / 255.)); return t; }();
        return all;
    }
    // Back again: the curve is steep near black, so the table goes by the square root.
    constexpr int FINE = 8192;
    const std::vector<uchar>& dull() {
        static const auto all = [] { std::vector<uchar> t(FINE + 1); for (int i = 0; i <= FINE; ++i) { const double r = double(i) / FINE; t[size_t(i)] = uchar(std::lround(Colour::encoded(r * r) * 255)); } return t; }();
        return all;
    }
    inline uchar code(float v) { return v <= 0 ? 0 : v >= 1 ? 255 : dull()[size_t(std::sqrt(v) * float(FINE) + 0.5f)]; }

    // Eight bits to a part, or sixteen for what goes into a file: all that works on pixels is written once for both.
    struct Eight {
        using Pixel = QRgb;
        static constexpr auto  SOLID = QImage::Format_RGB32, CLEAR = QImage::Format_ARGB32;
        static constexpr float MOST = 255;
        static int   r(Pixel p) { return qRed(p); }
        static int   g(Pixel p) { return qGreen(p); }
        static int   b(Pixel p) { return qBlue(p); }
        static int   a(Pixel p) { return qAlpha(p); }
        static const float* light() { return bright().data(); }
        static int   coded(float v) { return code(v); }
        static Pixel make(int r, int g, int b, int a) { return qRgba(r, g, b, a); }
    };
    struct Deep {
        using Pixel = QRgba64;
        static constexpr auto  SOLID = QImage::Format_RGBX64, CLEAR = QImage::Format_RGBA64;
        static constexpr float MOST = 65535;
        static int   r(Pixel p) { return p.red(); }
        static int   g(Pixel p) { return p.green(); }
        static int   b(Pixel p) { return p.blue(); }
        static int   a(Pixel p) { return p.alpha(); }
        static const float* light() {
            static const auto all = [] { std::vector<float> t(65536); for (int i = 0; i < 65536; ++i) t[size_t(i)] = float(Colour::linear(i / 65535.)); return t; }();
            return all.data();
        }
        static int coded(float v) {                            // the same table by the root, with what is between its entries
            static const auto all = [] { std::vector<float> t(FINE + 2); for (int i = 0; i <= FINE + 1; ++i) { const double q = double(i) / FINE; t[size_t(i)] = float(Colour::encoded(q * q) * 65535); } return t; }();
            if (!(v > 0)) return 0;
            if (v >= 1) return 65535;
            const float at = std::sqrt(v) * float(FINE);
            const auto  i  = size_t(at);
            return int(all[i] + (all[i + 1] - all[i]) * (at - float(i)) + 0.5f);
        }
        static Pixel make(int r, int g, int b, int a) { return QRgba64::fromRgba64(quint16(r), quint16(g), quint16(b), quint16(a)); }
    };
    bool isDeep(const QImage& i) { return i.depth() >= 64 || i.format() == QImage::Format_Grayscale16; }
    template <class Work> auto both(const QImage& i, Work&& work) { return isDeep(i) ? work(Deep{}) : work(Eight{}); }
    template <class D> const typename D::Pixel* line(const QImage& i, int y) { return reinterpret_cast<const typename D::Pixel*>(i.constScanLine(y)); }
    template <class D> typename D::Pixel* line(QImage& i, int y) { return reinterpret_cast<typename D::Pixel*>(i.scanLine(y)); }
    using Four = float __attribute__((vector_size(16)));       // red, green, blue and what is not see-through, all at once

    QImage flat(const QImage& i) {                             // one layout for each depth
        const auto want = isDeep(i) ? (i.hasAlphaChannel() ? Deep::CLEAR : Deep::SOLID) : (i.hasAlphaChannel() ? Eight::CLEAR : Eight::SOLID);
        return i.format() == want ? i : i.convertToFormat(want);
    }
    QImage eight(const QImage& i) { return flat(isDeep(i) ? i.convertToFormat(i.hasAlphaChannel() ? Eight::CLEAR : Eight::SOLID) : i); }
    QImage like(const QImage& i, const QSize& size, bool clear) {
        QImage out(size, isDeep(i) ? (clear ? Deep::CLEAR : i.format()) : clear ? Eight::CLEAR : i.format());
        if (out.isNull())
            return out;
        const double k = double(size.width()) / std::max(1, i.width());
        out.setDotsPerMeterX(std::max(1, int(i.dotsPerMeterX() * (i.size() == size ? 1 : k))));
        out.setDotsPerMeterY(std::max(1, int(i.dotsPerMeterY() * (i.size() == size ? 1 : k))));
        out.setColorSpace(i.colorSpace());
        return out;
    }
    inline const QRgb* row(const QImage& i, int y) { return reinterpret_cast<const QRgb*>(i.constScanLine(y)); }

    double lanczos(double x) {
        x = std::abs(x);
        if (x < 1e-8) return 1;
        if (x >= 3) return 0;
        const double p = M_PI * x;
        return 3 * std::sin(p) * std::sin(p / 3) / (p * p);
    }
    struct Share { int from; std::vector<float> weight; };
    std::vector<Share> shares(int was, double from, double step, int is) { // which old pixels a new one is made of
        std::vector<Share> all(static_cast<size_t>(is));
        const double wide = std::max(1., step), reach = 3 * wide;
        for (int i = 0; i < is; ++i) {
            const double middle = from + (i + 0.5) * step - 0.5;
            const int    b = std::clamp(int(std::floor(middle + reach)), 0, was - 1), a = std::clamp(int(std::ceil(middle - reach)), 0, b);
            auto&        s = all[size_t(i)];
            s.from = a;
            double sum = 0;
            for (int k = a; k <= b; ++k) {
                const double w = lanczos((k - middle) / wide);
                s.weight.push_back(float(w));
                sum += w;
            }
            if (std::abs(sum) < 1e-6)                          // past the edge: what is nearest
                std::fill(s.weight.begin(), s.weight.end(), 0.f), s.weight[middle < 0 ? 0 : s.weight.size() - 1] = 1, sum = 1;
            for (auto& w : s.weight)
                w = float(w / sum);
        }
        return all;
    }
    // A bell curve of its own for one part, along the lines and down: exact for the small widths that sharpening has.
    void bell(std::vector<float>& v, int w, int h, double sigma) {
        const int          reach = std::max(1, int(std::ceil(3 * sigma)));
        std::vector<float> k(size_t(reach) + 1);
        double             sum = 0;
        for (int i = 0; i <= reach; ++i) sum += (i ? 2 : 1) * std::exp(-i * i / (2 * sigma * sigma));
        for (int i = 0; i <= reach; ++i) k[size_t(i)] = float(std::exp(-i * i / (2 * sigma * sigma)) / sum);
        std::vector<float> across(v.size());
        Develop::bands(h, [&](int y0, int y1) {
            std::vector<float> wide(size_t(w + 2 * reach));
            for (int y = y0; y < y1; ++y) {
                const float* s = v.data() + qsizetype(y) * w;
                std::fill_n(wide.begin(), reach, s[0]);
                std::copy_n(s, w, wide.begin() + reach);
                std::fill_n(wide.begin() + reach + w, reach, s[w - 1]);
                float*       d = across.data() + qsizetype(y) * w;
                const float* m = wide.data() + reach;
                for (int x = 0; x < w; ++x) d[x] = k[0] * m[x];
                for (int i = 1; i <= reach; ++i)
                    for (int x = 0; x < w; ++x) d[x] += k[size_t(i)] * (m[x - i] + m[x + i]);
            }
        });
        Develop::bands(h, [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                float* d = v.data() + qsizetype(y) * w;
                const auto at = [&](int l) { return across.data() + qsizetype(std::clamp(l, 0, h - 1)) * w; };
                const float* s = at(y);
                for (int x = 0; x < w; ++x) d[x] = k[0] * s[x];
                for (int i = 1; i <= reach; ++i) {
                    const float *p = at(y - i), *q = at(y + i);
                    for (int x = 0; x < w; ++x) d[x] += k[size_t(i)] * (p[x] + q[x]);
                }
            }
        });
    }

    // Three boxes in a row are as good as a bell curve of the width σ: w = sqrt(12σ²/3 + 1).
    void soften(std::vector<float>& v, int w, int h, int parts, double sigma) {
        const int radius = std::max(0, int(std::lround((std::sqrt(4 * sigma * sigma + 1) - 1) / 2)));
        if (!radius)
            return;
        const auto pass = [&](bool down) {
            const int n = down ? h : w, lines = down ? w : h;
            const qsizetype step = down ? qsizetype(w) * parts : parts;
            Develop::bands(lines, [&](int from, int to) {
                std::vector<float> was(static_cast<size_t>(n));
                for (int l = from; l < to; ++l)
                    for (int c = 0; c < parts; ++c) {
                        float* at = v.data() + (down ? qsizetype(l) * parts : qsizetype(l) * w * parts) + c;
                        for (int i = 0; i < n; ++i)
                            was[size_t(i)] = at[i * step];
                        double sum = 0;
                        for (int i = -radius; i <= radius; ++i)
                            sum += was[size_t(std::clamp(i, 0, n - 1))];
                        for (int i = 0; i < n; ++i) {
                            at[i * step] = float(sum / (2 * radius + 1));
                            sum += was[size_t(std::min(n - 1, i + radius + 1))] - was[size_t(std::max(0, i - radius))];
                        }
                    }
            });
        };
        for (int round = 0; round < 3; ++round) {
            pass(false);
            pass(true);
        }
    }
}

void Develop::bands(int count, const std::function<void(int, int)>& work) {
    const int hands = std::clamp(std::min(QThread::idealThreadCount(), count / 16), 1, 8);
    if (hands == 1)
        return work(0, count);
    std::vector<std::thread> all;
    for (int i = 1; i < hands; ++i)
        all.emplace_back([&, i] { work(int(qint64(count) * i / hands), int(qint64(count) * (i + 1) / hands)); });
    work(0, count / hands);
    for (auto& t : all)
        t.join();
}

// ---- light --------------------------------------------------------------------------------------------------------------------
bool Light::plain() const {
    return exposure == 0 && contrast == 0 && highlights == 0 && shadows == 0 && black == 0 && white == 1 && middle == 1 && warmth == 0 && tint == 0 && saturation == 0 && sepia == 0 && sharpness == 0;
}
QVariantMap Light::map() const {
    return {{"exposure", exposure}, {"contrast", contrast}, {"highlights", highlights}, {"shadows", shadows}, {"black", black}, {"white", white}, {"middle", middle}, {"warmth", warmth}, {"tint", tint}, {"saturation", saturation}, {"sepia", sepia}, {"sharpness", sharpness}};
}
Light Light::read(const QVariantMap& m) {
    Light      l;
    const auto get = [&](const char* name, double usual, double least, double most) {
        const double v = m.value(QLatin1String(name), usual).toDouble();
        return std::isfinite(v) ? std::clamp(v, least, most) : usual;
    };
    l.exposure   = get("exposure", 0, -4, 4);
    l.contrast   = get("contrast", 0, -1, 1);
    l.highlights = get("highlights", 0, -1, 1);
    l.shadows    = get("shadows", 0, -1, 1);
    l.black      = get("black", 0, 0, 0.98);
    l.white      = std::max(l.black + 0.02, get("white", 1, 0.02, 1));
    l.middle     = get("middle", 1, 0.2, 5);
    l.warmth     = get("warmth", 0, -1, 1);
    l.tint       = get("tint", 0, -1, 1);
    l.saturation = get("saturation", 0, -1, 1);
    l.sepia      = get("sepia", 0, 0, 1);
    l.sharpness  = get("sharpness", 0, 0, 1);
    return l;
}

double Develop::tone(const Light& l, double v) {
    if (l.exposure != 0) {
        const double k = std::pow(2, l.exposure);
        double       y = Colour::linear(v) * k;
        if (k > 1 && y > 0.5) {                                // what gets too bright is pressed together, not cut: from half on u·(1 + u/U²)/(1 + u),
            const double u = (y - 0.5) / 0.5, white = (k - 0.5) / 0.5; // which leaves with the slope it came with and brings white to 1
            y = 0.5 + 0.5 * u * (1 + u / (white * white)) / (1 + u);
        }
        v = Colour::encoded(std::clamp(y, 0., 1.));
    }
    v = std::pow(std::clamp((v - l.black) / (l.white - l.black), 0., 1.), 1 / l.middle);
    // Shadows and highlights are humps on either side: v·(1-v)³ and v³·(1-v). With 1.1 as the most the curve never falls.
    v += l.shadows * 1.1 * v * std::pow(1 - v, 3) + l.highlights * 1.1 * v * v * v * (1 - v);
    if (l.contrast > 0) {                                      // an S through the middle, whose ends are at 0 and 1
        const double steep = 1 + 7 * l.contrast, s = [&](double x) { return 1 / (1 + std::exp(-steep * (x - 0.5))); }(v), a = 1 / (1 + std::exp(steep / 2)), b = 1 - a;
        v += (std::clamp((s - a) / (b - a), 0., 1.) - v) * std::min(1., l.contrast * 3);
    } else
        v = 0.5 + (v - 0.5) * (1 + 0.85 * l.contrast);
    return std::clamp(v, 0., 1.);
}

Develop::Glass Develop::glass(const Light& l) {
    // Warmer means that the picture was lit by a lamp bluer than it says: mired is even to the eye, 1e6/K.
    const double mired = 1e6 / 6504 + (l.warmth > 0 ? -l.warmth * 85 : -l.warmth * 170);
    auto         m     = Colour::balance(1e6 / mired, l.tint);
    // A white balance must not change how light a grey is.
    if (l.warmth != 0 || l.tint != 0) {
        const auto   w = Colour::times(m, {1, 1, 1});
        const double y = 0.2126 * w[0] + 0.7152 * w[1] + 0.0722 * w[2];
        for (auto& r : m)
            for (auto& v : r)
                v /= y;
    } else
        m = {{{1, 0, 0}, {0, 1, 0}, {0, 0, 1}}};
    Glass g;
    for (size_t i = 0; i < 9; ++i) g.balance[i] = float(m[i / 3][i % 3]);
    g.rich  = float(l.saturation < 0 ? 1 + l.saturation : 1 + 1.4 * l.saturation);
    g.brown = float(l.sepia);
    g.sharp = float(l.sharpness * 1.6);
    return g;
}

double Develop::softness(const QSizeF& picture) { return std::max(0.7, std::min(picture.width(), picture.height()) / 1400); }
int    Develop::reach(double sigma) { return std::max(1, int(std::ceil(3 * sigma))); }

// What stands out from its neighbourhood, in brightness as it is encoded: that is what sharpening adds once more. The faintest is left
// out, for it is noise.
std::vector<float> Develop::edges(const QImage& given, double sigma) {
    const auto         from = flat(given);
    const int          w = from.width(), h = from.height();
    std::vector<float> own(size_t(w) * size_t(h));
    if (own.empty() || sigma < 0.2)                            // finer than a pixel: there is nothing to see
        return std::vector<float>(own.size(), 0.f);
    both(from, [&](auto depth) {
        using D = decltype(depth);
        bands(h, [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                const auto* s = line<D>(from, y);
                float*      d = own.data() + qsizetype(y) * w;
                for (int x = 0; x < w; ++x) d[x] = (0.299f * float(D::r(s[x])) + 0.587f * float(D::g(s[x])) + 0.114f * float(D::b(s[x]))) / D::MOST;
            }
        });
        return 0;
    });
    auto soft = own;
    bell(soft, w, h, sigma);
    bands(h, [&](int y0, int y1) {
        for (qsizetype i = qsizetype(y0) * w; i < qsizetype(y1) * w; ++i) {
            const float e = own[size_t(i)] - soft[size_t(i)];
            own[size_t(i)] = std::clamp(e > 0 ? std::max(0.f, e - 1 / 255.f) : std::min(0.f, e + 1 / 255.f), -0.25f, 0.25f);
        }
    });
    return own;
}

QImage Develop::lit(const QImage& given, const Light& l, const Stop& stop, double sigma) {
    if (given.isNull() || l.plain())
        return given;
    const auto from = flat(given);
    auto       out  = like(from, from.size(), from.hasAlphaChannel());
    if (out.isNull())
        return {};
    // The curve of brightness as a factor for the light Y: colours keep their hue, for all three parts are scaled alike.
    constexpr int      N = 4096;
    std::vector<float> factor(N + 1);
    for (int i = 0; i <= N; ++i) {
        const double r = double(i) / N, y = r * r;             // the root again, for dark parts
        factor[size_t(i)] = float(y > 0 ? Colour::linear(tone(l, Colour::encoded(y))) / y : 0);
    }
    factor[0] = factor[1];
    const auto  way = glass(l);
    const auto& m   = way.balance;
    const float rich = way.rich, brown = way.brown;
    std::vector<float> more;
    if (l.sharpness > 0)
        more = edges(from, sigma > 0 ? sigma : softness(from.size()));
    const int w = from.width();
    both(from, [&](auto depth) {
        using D = decltype(depth);
        const float* table = D::light();
        bands(from.height(), [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                if (stop && (y & 31) == 0 && stop())
                    return;
                const auto*  s = line<D>(from, y);
                auto*        d = line<D>(out, y);
                const float* e = more.empty() ? nullptr : more.data() + qsizetype(y) * w;
                for (int x = 0; x < w; ++x) {
                    float r0, g0, b0;
                    if (e && e[x] != 0) {
                        const float k = std::clamp(e[x] * way.sharp, -0.235f, 0.235f);
                        const auto  add = [&](int v) { return Deep::light()[size_t(std::clamp(float(v) / D::MOST + k, 0.f, 1.f) * 65535.f + 0.5f)]; };
                        r0 = add(D::r(s[x])); g0 = add(D::g(s[x])); b0 = add(D::b(s[x]));
                    } else {
                        r0 = table[D::r(s[x])]; g0 = table[D::g(s[x])]; b0 = table[D::b(s[x])];
                    }
                    float r = std::max(0.f, m[0] * r0 + m[1] * g0 + m[2] * b0), g = std::max(0.f, m[3] * r0 + m[4] * g0 + m[5] * b0), b = std::max(0.f, m[6] * r0 + m[7] * g0 + m[8] * b0);
                    float light = 0.2126f * r + 0.7152f * g + 0.0722f * b;
                    const float at = std::sqrt(std::min(1.f, light)) * float(N);
                    const auto  i  = size_t(at);
                    const float k  = i >= size_t(N) ? factor[N] / std::max(1.f, light) : factor[i] + (factor[i + 1] - factor[i]) * (at - float(i));
                    r *= k; g *= k; b *= k; light *= k;
                    r = light + (r - light) * rich;
                    g = light + (g - light) * rich;
                    b = light + (b - light) * rich;
                    if (brown > 0) {                           // the tone of an old print: its light is kept, 0.2126·1.32 + 0.7152·0.96 + 0.0722·0.46 = 1
                        r += (light * 1.317f - r) * brown;
                        g += (light * 0.960f - g) * brown;
                        b += (light * 0.463f - b) * brown;
                    }
                    // Too much of one part: towards grey of the same light until it fits, instead of a wrong hue.
                    const float most = std::max(r, std::max(g, b)), least = std::min(r, std::min(g, b));
                    float keep = 1;
                    if (most > 1 && most > light) keep = std::min(keep, std::max(0.f, (1 - light) / (most - light)));
                    if (least < 0 && light > least) keep = std::min(keep, light / (light - least));
                    if (keep < 1) { r = light + (r - light) * keep; g = light + (g - light) * keep; b = light + (b - light) * keep; }
                    d[x] = D::make(D::coded(r), D::coded(g), D::coded(b), D::a(s[x]));
                }
            }
        });
        return 0;
    });
    return stop && stop() ? QImage() : out;
}

Develop::Histogram Develop::count(const QImage& given) {
    Histogram h;
    if (given.isNull())
        return h;
    const auto i    = eight(qint64(given.width()) * given.height() > 1500000 ? given.scaled(1200, 1200, Qt::KeepAspectRatio, Qt::FastTransformation) : given);
    for (int y = 0; y < i.height(); ++y)
        for (const auto *p = row(i, y), *end = p + i.width(); p < end; ++p) {
            if (qAlpha(*p) < 8)
                continue;
            ++h.red[size_t(qRed(*p))];
            ++h.green[size_t(qGreen(*p))];
            ++h.blue[size_t(qBlue(*p))];
            ++h.light[size_t(code(0.2126f * bright()[size_t(qRed(*p))] + 0.7152f * bright()[size_t(qGreen(*p))] + 0.0722f * bright()[size_t(qBlue(*p))]))];
        }
    return h;
}

Light Develop::levels(const Histogram& h) {
    Light  l;
    qint64 all = 0;
    for (const int n : h.light)
        all += n;
    if (!all)
        return l;
    const auto share = [&](double part) { qint64 sum = 0; for (int i = 0; i < 256; ++i) if ((sum += h.light[size_t(i)]) > all * part) return i / 255.; return 1.; };
    const double low = share(0.001), high = share(0.999), half = share(0.5);
    if (high - low < 0.06)                                     // one colour only: nothing to spread
        return l;
    l.black = std::min(low, 0.35);
    l.white = std::max(high, 0.6);
    // The middle of the pixels goes half the way to a middle grey, x^(1/g) = 0.46.
    const double m = std::clamp((half - l.black) / (l.white - l.black), 0.02, 0.98);
    l.middle = std::clamp(std::sqrt(std::log(m) / std::log(0.46)), 0.7, 1.5);
    return l;
}

// ---- size and shape --------------------------------------------------------------------------------------------------------------
namespace {
    template <class In, class Out> void sample(const QImage& from, QImage& out, const QRectF& part, const Stop& stop) {
        const auto across = shares(from.width(), part.x(), part.width() / out.width(), out.width()), down = shares(from.height(), part.y(), part.height() / out.height(), out.height());
        const bool clear  = from.hasAlphaChannel();
        const int  w = out.width(), first = across.front().from, last = across.back().from + int(across.back().weight.size());
        size_t     tall = 0;
        for (const auto& s : down) tall = std::max(tall, s.weight.size());
        const float* table = In::light();
        Develop::bands(out.height(), [&](int y0, int y1) {
            // Only the lines that are needed now are kept, each already as wide as the new picture.
            std::vector<std::vector<Four>> kept(tall + 1);
            std::vector<int>               which(tall + 1, -1);
            std::vector<Four>              own(size_t(last - first));
            const auto row = [&](int y) -> const Four* {
                const auto slot = size_t(y) % kept.size();
                auto&      l    = kept[slot];
                if (which[slot] == y)
                    return l.data();
                which[slot] = y;
                l.resize(size_t(w));
                const auto* s = line<In>(from, y) + first;
                if (clear)
                    for (size_t x = 0; x < own.size(); ++x) { const float a = float(In::a(s[x])) / In::MOST; own[x] = Four{table[In::r(s[x])] * a, table[In::g(s[x])] * a, table[In::b(s[x])] * a, a}; }
                else
                    for (size_t x = 0; x < own.size(); ++x) own[x] = Four{table[In::r(s[x])], table[In::g(s[x])], table[In::b(s[x])], 1};
                for (int x = 0; x < w; ++x) {
                    const auto& p = across[size_t(x)];
                    const Four* o = own.data() + (p.from - first);
                    Four        sum{};
                    for (size_t k = 0; k < p.weight.size(); ++k) sum += o[k] * p.weight[k];
                    l[size_t(x)] = sum;
                }
                return l.data();
            };
            std::vector<Four> sum(static_cast<size_t>(w));
            for (int y = y0; y < y1; ++y) {
                if (stop && stop())
                    return;
                const auto& p = down[size_t(y)];
                std::fill(sum.begin(), sum.end(), Four{});
                for (size_t k = 0; k < p.weight.size(); ++k) {
                    const Four* l = row(p.from + int(k));
                    const float q = p.weight[k];
                    for (size_t x = 0; x < sum.size(); ++x) sum[x] += l[x] * q;
                }
                auto* d = line<Out>(out, y);
                if (clear)
                    for (int x = 0; x < w; ++x) {
                        const Four& s = sum[size_t(x)];
                        const float a = std::clamp(s[3], 0.f, 1.f), k = a > 1e-4f ? 1 / a : 0.f;
                        d[x] = Out::make(Out::coded(s[0] * k), Out::coded(s[1] * k), Out::coded(s[2] * k), int(a * Out::MOST + 0.5f));
                    }
                else
                    for (int x = 0; x < w; ++x) { const Four& s = sum[size_t(x)]; d[x] = Out::make(Out::coded(s[0]), Out::coded(s[1]), Out::coded(s[2]), int(Out::MOST)); }
            }
        });
    }
}
QImage Develop::window(const QImage& given, const QRectF& part, const QSize& to, bool deep, bool pixels, const Stop& stop) {
    if (given.isNull() || to.isEmpty() || part.isEmpty())
        return {};
    const auto from  = flat(given);
    const bool clear = from.hasAlphaChannel(), was = isDeep(from);
    deep |= was;
    const QPoint at = part.topLeft().toPoint();
    if (part.size() == QSizeF(to) && part.topLeft() == QPointF(at)) { // pixel for pixel
        auto out = from.rect() == QRect(at, to) ? from : from.copy(QRect(at, to));
        if (deep && !was) out = out.convertToFormat(clear ? Deep::CLEAR : Deep::SOLID);
        out.setColorSpace(from.colorSpace());
        return out;
    }
    if (pixels) {                                              // much enlarged one wants to see the pixels, not a guess of what is between them
        QImage           out(to, from.format());
        std::vector<int> x_(static_cast<size_t>(to.width()));
        for (int x = 0; x < to.width(); ++x) x_[size_t(x)] = std::clamp(int(std::floor(part.x() + (x + 0.5) * part.width() / to.width())), 0, from.width() - 1);
        for (int y = 0; y < to.height(); ++y) {
            const int sy = std::clamp(int(std::floor(part.y() + (y + 0.5) * part.height() / to.height())), 0, from.height() - 1);
            both(from, [&](auto depth) { using D = decltype(depth); const auto* s = line<D>(from, sy); auto* d = line<D>(out, y); for (size_t x = 0; x < x_.size(); ++x) d[x] = s[x_[x]]; return 0; });
        }
        return out;
    }
    QImage out(to, deep ? (clear ? Deep::CLEAR : Deep::SOLID) : clear ? Eight::CLEAR : Eight::SOLID);
    if (out.isNull())
        return {};
    was ? sample<Deep, Deep>(from, out, part, stop) : deep ? sample<Eight, Deep>(from, out, part, stop) : sample<Eight, Eight>(from, out, part, stop);
    if (stop && stop())
        return {};
    out.setDotsPerMeterX(std::max(1, int(from.dotsPerMeterX() * to.width() / part.width())));
    out.setDotsPerMeterY(std::max(1, int(from.dotsPerMeterY() * to.width() / part.width())));
    out.setColorSpace(from.colorSpace());
    return out;
}
QImage Develop::scaled(const QImage& given, const QSize& to, const Stop& stop) {
    if (given.isNull() || to.isEmpty() || to == given.size())
        return given;
    return window(given, QRectF(QPointF(), given.size()), to, false, false, stop);
}

QImage Develop::turned(const QImage& image, int quarters) {
    quarters = ((quarters % 4) + 4) % 4;
    if (!quarters || image.isNull())
        return image;
    auto out = image.transformed(QTransform().rotate(90 * quarters));
    if (quarters % 2) {
        out.setDotsPerMeterX(image.dotsPerMeterY());
        out.setDotsPerMeterY(image.dotsPerMeterX());
    }
    return out;
}
QImage Develop::mirrored(const QImage& image, bool upsideDown) { return image.flipped(upsideDown ? Qt::Vertical : Qt::Horizontal); }

QPolygonF Develop::frame(const QRectF& box, double degrees) {
    const auto c  = box.center();
    const auto by = QTransform().translate(c.x(), c.y()).rotate(degrees).translate(-c.x(), -c.y());
    return QPolygonF{by.map(box.topLeft()), by.map(box.topRight()), by.map(box.bottomRight()), by.map(box.bottomLeft())};
}
double Develop::room(const QSizeF& picture, const QSizeF& box, double degrees) {
    // The turned box is as wide as w·cos + h·sin: that must fit, and so must its height.
    const double a = std::abs(degrees) * M_PI / 180, c = std::cos(a), s = std::sin(a);
    return std::min(picture.width() / (box.width() * c + box.height() * s), picture.height() / (box.width() * s + box.height() * c));
}
QSize Develop::sizeOf(const QPolygonF& p) {
    const auto side = [&](int a, int b) { const auto d = p[b] - p[a]; return std::hypot(d.x(), d.y()); };
    return {std::max(1, int(std::lround(std::max(side(0, 1), side(3, 2))))), std::max(1, int(std::lround(std::max(side(0, 3), side(1, 2)))))};
}

QImage Develop::taken(const QImage& given, const QPolygonF& corners, const QSize& to, const Stop& stop) {
    if (given.isNull() || corners.size() != 4 || to.isEmpty())
        return {};
    // Upright, whole pixels, same size: a copy loses nothing.
    const QRectF box(corners[0], corners[2]);
    if (corners[1] == box.topRight() && corners[3] == box.bottomLeft() && box.topLeft() == QPointF(box.topLeft().toPoint()) && box.size() == QSizeF(to)) {
        auto out = given.copy(box.toRect());
        out.setColorSpace(given.colorSpace());
        return out;
    }
    QTransform back;                                           // from the new picture into the old one
    if (!QTransform::quadToQuad(QPolygonF(QRectF(0, 0, to.width(), to.height())).first(4), corners, back))
        return {};
    back.type();                                               // it is worked out when it is first asked for, which must not be by several at once
    const bool leaves = std::any_of(corners.begin(), corners.end(), [&](const QPointF& p) { return !QRectF(-0.5, -0.5, given.width() + 1, given.height() + 1).contains(p); });
    // Constant: a line that is asked for to be written makes a copy of its own of a picture that others have too, and here several would at once.
    const auto from = [&] { const auto i = flat(given); return leaves && !i.hasAlphaChannel() ? i.convertToFormat(isDeep(i) ? Deep::CLEAR : Eight::CLEAR) : i; }();
    // Much smaller than it was: first down to about twice the size, so that no pixel is skipped.
    if (const double k = std::min(double(sizeOf(corners).width()) / to.width(), double(sizeOf(corners).height()) / to.height()); k > 2.2) {
        const QSize half(std::max(1, int(from.width() * 2 / k)), std::max(1, int(from.height() * 2 / k)));
        return taken(scaled(from, half, stop), QTransform::fromScale(double(half.width()) / from.width(), double(half.height()) / from.height()).map(corners), to, stop);
    }
    auto out = like(from, to, from.hasAlphaChannel());
    if (out.isNull())
        return {};
    out.setDotsPerMeterX(given.dotsPerMeterX());
    out.setDotsPerMeterY(given.dotsPerMeterY());
    const int w = from.width(), h = from.height();
    both(from, [&](auto depth) {
        using D = decltype(depth);
        const float* table = D::light();
        bands(to.height(), [&](int y0, int y1) {
            for (int y = y0; y < y1; ++y) {
                if (stop && stop())
                    return;
                auto* d = line<D>(out, y);
                for (int x = 0; x < to.width(); ++x) {
                    const QPointF p = back.map(QPointF(x + 0.5, y + 0.5));
                    const double  u = p.x() - 0.5, v = p.y() - 0.5;
                    const int     ix = int(std::floor(u)), iy = int(std::floor(v));
                    // Catmull-Rom over sixteen pixels: sharper than the mean of four.
                    const auto cubic = [](float t, float* c) { c[0] = ((-t + 2) * t - 1) * t / 2; c[1] = ((3 * t - 5) * t * t + 2) / 2; c[2] = ((-3 * t + 4) * t + 1) * t / 2; c[3] = (t - 1) * t * t / 2; };
                    float      cx[4], cy[4];
                    cubic(float(u - ix), cx);
                    cubic(float(v - iy), cy);
                    Four sum{};
                    for (int j = 0; j < 4; ++j) {
                        const int   yy = iy - 1 + j;
                        const auto* s  = line<D>(from, std::clamp(yy, 0, h - 1));
                        for (int i = 0; i < 4; ++i) {
                            const int   xx = ix - 1 + i;
                            const auto  q  = s[std::clamp(xx, 0, w - 1)];
                            const bool  in = xx >= 0 && yy >= 0 && xx < w && yy < h;
                            const float o  = (in || !leaves ? float(D::a(q)) / D::MOST : 0.f) * cx[i] * cy[j];
                            sum += Four{table[D::r(q)], table[D::g(q)], table[D::b(q)], 1} * o;
                        }
                    }
                    const float k = sum[3] > 1e-3f ? 1 / sum[3] : 0;
                    d[x] = D::make(D::coded(sum[0] * k), D::coded(sum[1] * k), D::coded(sum[2] * k), int(std::clamp(sum[3], 0.f, 1.f) * D::MOST + 0.5f));
                }
            }
        });
        return 0;
    });
    return stop && stop() ? QImage() : out;
}

// ---- parts of it -----------------------------------------------------------------------------------------------------------------
QImage Develop::maskOf(const QSize& size, const QPainterPath& where) {
    QImage mask(size, QImage::Format_Alpha8);
    mask.fill(0);
    QPainter p(&mask);
    p.setRenderHint(QPainter::Antialiasing);
    p.fillPath(where, Qt::black);
    return mask;
}

QImage Develop::blurred(const QImage& given, const QPainterPath& where, double radius) {
    const auto from = flat(given);
    const auto area = where.boundingRect().toAlignedRect().adjusted(-2, -2, 2, 2).intersected(from.rect());
    if (area.isEmpty())
        return given;
    // What is blurred is only the inside, so nothing from the outside leaks in and, more important, the inside can not be told from what is left.
    const int          w = area.width(), h = area.height();
    std::vector<float> v(size_t(w) * size_t(h) * 4);
    const auto         mask = maskOf(from.size(), where);
    auto               out  = from.copy();
    both(from, [&](auto depth) {
        using D = decltype(depth);
        const float* table = D::light();
        for (int y = 0; y < h; ++y) {
            const auto* s = line<D>(from, area.y() + y) + area.x();
            for (int x = 0; x < w; ++x) {
                float* d = v.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
                const float a = float(D::a(s[x])) / D::MOST;
                d[0] = table[D::r(s[x])] * a; d[1] = table[D::g(s[x])] * a; d[2] = table[D::b(s[x])] * a; d[3] = a;
            }
        }
        soften(v, w, h, 4, radius);
        for (int y = 0; y < h; ++y) {
            auto*       d = line<D>(out, area.y() + y) + area.x();
            const auto* m = mask.constScanLine(area.y() + y) + area.x();
            for (int x = 0; x < w; ++x) {
                const float* s = v.data() + (size_t(y) * size_t(w) + size_t(x)) * 4;
                if (!m[x])
                    continue;
                const float a = s[3], k = a > 1e-4f ? 1 / a : 0, t = float(m[x]) / 255.f;
                const auto  mix = [&](int was, float is) { return int(float(was) + (is - float(was)) * t + 0.5f); };
                d[x] = D::make(mix(D::r(d[x]), float(D::coded(s[0] * k))), mix(D::g(d[x]), float(D::coded(s[1] * k))), mix(D::b(d[x]), float(D::coded(s[2] * k))), mix(D::a(d[x]), a * D::MOST));
            }
        }
        return 0;
    });
    return out;
}

QImage Develop::pixelated(const QImage& given, const QPainterPath& where, int size) {
    const auto from = flat(given);
    const auto area = where.boundingRect().toAlignedRect().intersected(from.rect());
    size            = std::max(2, size);
    if (area.isEmpty())
        return given;
    const auto mask = maskOf(from.size(), where);
    auto       out  = from.copy();
    both(from, [&](auto depth) {
        using D = decltype(depth);
        const float* table = D::light();
        for (int by = area.top(); by <= area.bottom(); by += size)
            for (int bx = area.left(); bx <= area.right(); bx += size) {
                const QRect b = QRect(bx, by, size, size).intersected(area);
                double r = 0, g = 0, bl = 0, a = 0;
                for (int y = b.top(); y <= b.bottom(); ++y)
                    for (int x = b.left(); x <= b.right(); ++x) {
                        const auto   p = line<D>(from, y)[x];
                        const double o = double(D::a(p)) / D::MOST;
                        r += o * table[D::r(p)]; g += o * table[D::g(p)]; bl += o * table[D::b(p)]; a += o;
                    }
                const double k    = a > 1e-4 ? 1 / a : 0;
                const auto   mean = D::make(D::coded(float(r * k)), D::coded(float(g * k)), D::coded(float(bl * k)), int(a / (double(b.width()) * b.height()) * D::MOST + 0.5));
                for (int y = b.top(); y <= b.bottom(); ++y)
                    for (int x = b.left(); x <= b.right(); ++x)
                        if (mask.constScanLine(y)[x] > 127)
                            line<D>(out, y)[x] = mean;
            }
        return 0;
    });
    return out;
}

QImage Develop::inverted(const QImage& image) {
    auto out = flat(image).copy();
    out.invertPixels(QImage::InvertRgb);
    return out;
}

QImage Develop::alike(const QImage& given, const QPoint& seed, double tolerance, bool joined) {
    const auto from = eight(given);
    QImage     mask(from.size(), QImage::Format_Alpha8);
    mask.fill(0);
    if (!from.rect().contains(seed))
        return mask;
    // How far apart two colours are to the eye: the distance in OKLab, where 0.02 is just seen. A table for each part keeps it quick.
    const auto  near = [&](QRgb p) -> int {
        static thread_local QRgb was = 0;
        static thread_local std::array<double, 3> lab{};
        if (p != was) { lab = Colour::oklab(QColor(p)); was = p; }
        static thread_local QRgb middle = 0;
        static thread_local std::array<double, 3> aim{};
        const QRgb s = row(from, seed.y())[seed.x()];
        if (s != middle || (aim[0] == 0 && aim[1] == 0)) { aim = Colour::oklab(QColor(s)); middle = s; }
        const double d = std::sqrt((lab[0] - aim[0]) * (lab[0] - aim[0]) + 2 * (lab[1] - aim[1]) * (lab[1] - aim[1]) + 2 * (lab[2] - aim[2]) * (lab[2] - aim[2]));
        return int(std::clamp((tolerance * 1.25 + 0.004 - d) / (tolerance * 0.25 + 0.004), 0., 1.) * 255); // the last fifth is a soft edge
    };
    const int w = from.width(), h = from.height();
    if (!joined) {
        bands(h, [&](int y0, int y1) { for (int y = y0; y < y1; ++y) { const auto* s = row(from, y); auto* m = mask.bits() + y * mask.bytesPerLine(); for (int x = 0; x < w; ++x) m[x] = uchar(near(s[x])); } });
        return mask;
    }
    std::vector<QPoint> open{seed};
    std::vector<bool>   seen(size_t(w) * size_t(h), false);
    while (!open.empty()) {                                    // line by line, as paint runs
        const auto p = open.back();
        open.pop_back();
        const auto* s = row(from, p.y());
        const auto  at = size_t(p.y()) * size_t(w);
        if (seen[at + size_t(p.x())] || near(s[p.x()]) == 0)
            continue;
        int a = p.x(), b = p.x();
        while (a > 0 && !seen[at + size_t(a) - 1] && near(s[a - 1]) > 0) --a;
        while (b < w - 1 && !seen[at + size_t(b) + 1] && near(s[b + 1]) > 0) ++b;
        auto* m = mask.bits() + p.y() * mask.bytesPerLine();
        for (int x = a; x <= b; ++x) {
            seen[at + size_t(x)] = true;
            m[x]                 = uchar(near(s[x]));
        }
        for (const int y : {p.y() - 1, p.y() + 1}) {
            if (y < 0 || y >= h)
                continue;
            const auto* t  = row(from, y);
            const auto  to = size_t(y) * size_t(w);
            for (int x = a; x <= b; ++x)
                if (m[x] > 127 && !seen[to + size_t(x)] && near(t[x]) > 0 && (x == a || seen[to + size_t(x) - 1] || near(t[x - 1]) == 0))
                    open.push_back({x, y});
        }
    }
    return mask;
}

QImage Develop::background(const QImage& given, double tolerance) {
    const auto from = eight(given);
    QImage     all(from.size(), QImage::Format_Alpha8);
    all.fill(0);
    if (from.width() < 3 || from.height() < 3)
        return all;
    // From every place on the edge that is not yet part of it and has a colour that most of the edge has.
    std::vector<QPoint> rim;
    for (int i = 0; i < 24; ++i) {
        const int x = (from.width() - 1) * i / 23, y = (from.height() - 1) * i / 23;
        rim.insert(rim.end(), {{x, 0}, {x, from.height() - 1}, {0, y}, {from.width() - 1, y}});
    }
    std::array<double, 3> mean{};
    std::vector<std::array<double, 3>> labs;
    for (const auto& p : rim) labs.push_back(Colour::oklab(QColor(row(from, p.y())[p.x()])));
    for (int k = 0; k < 3; ++k) {
        std::vector<double> v;
        for (const auto& l : labs) v.push_back(l[size_t(k)]);
        std::nth_element(v.begin(), v.begin() + long(v.size() / 2), v.end());
        mean[size_t(k)] = v[v.size() / 2];
    }
    for (size_t i = 0; i < rim.size(); ++i) {
        const auto& p = rim[i];
        const auto& l = labs[i];
        if (all.constScanLine(p.y())[p.x()] || qAlpha(row(from, p.y())[p.x()]) == 0 || std::hypot(l[0] - mean[0], l[1] - mean[1], l[2] - mean[2]) > tolerance)
            continue;
        const auto one = alike(from, p, tolerance, true);
        for (int y = 0; y < all.height(); ++y) {
            auto*       d = all.scanLine(y);
            const auto* s = one.constScanLine(y);
            for (int x = 0; x < all.width(); ++x)
                d[x] = std::max(d[x], s[x]);
        }
    }
    return all;
}

QImage Develop::opposite(const QImage& mask) {
    auto out = mask.copy();
    for (int y = 0; y < out.height(); ++y)
        for (auto *p = out.scanLine(y), *end = p + out.width(); p < end; ++p)
            *p = uchar(255 - *p);
    return out;
}
QRect Develop::boundsOf(const QImage& mask) {
    int l = mask.width(), t = mask.height(), r = -1, b = -1;
    for (int y = 0; y < mask.height(); ++y) {
        const auto* m = mask.constScanLine(y);
        for (int x = 0; x < mask.width(); ++x)
            if (m[x] > 127) {
                l = std::min(l, x);
                r = std::max(r, x);
                t = std::min(t, y);
                b = y;
            }
    }
    return r < 0 ? QRect() : QRect(QPoint(l, t), QPoint(r, b));
}
QImage Develop::erased(const QImage& image, const QImage& mask) {
    auto out = image.convertToFormat(isDeep(image) ? Deep::CLEAR : Eight::CLEAR);
    both(out, [&](auto depth) {
        using D = decltype(depth);
        for (int y = 0; y < std::min(out.height(), mask.height()); ++y) {
            auto*       d = line<D>(out, y);
            const auto* m = mask.constScanLine(y);
            for (int x = 0; x < std::min(out.width(), mask.width()); ++x)
                if (m[x]) {
                    const int a = int(qint64(D::a(d[x])) * (255 - m[x]) / 255);
                    d[x]        = a ? D::make(D::r(d[x]), D::g(d[x]), D::b(d[x]), a) : D::make(0, 0, 0, 0); // and the colour that nobody sees any more is gone too
                }
        }
        return 0;
    });
    return out;
}
QImage Develop::cut(const QImage& image, const QImage& mask) {
    const auto area = boundsOf(mask);
    return area.isEmpty() ? QImage() : erased(image, opposite(mask)).copy(area);
}

QImage Develop::difference(const QImage& a, const QImage& b) {
    auto       p = eight(a).convertToFormat(QImage::Format_RGB32);
    const auto q = eight(b.size() == a.size() ? b : b.scaled(a.size(), Qt::IgnoreAspectRatio, Qt::SmoothTransformation)).convertToFormat(QImage::Format_RGB32);
    for (int y = 0; y < p.height(); ++y) {
        auto*       d = reinterpret_cast<QRgb*>(p.scanLine(y));
        const auto* s = row(q, y);
        for (int x = 0; x < p.width(); ++x)
            d[x] = qRgb(std::abs(qRed(d[x]) - qRed(s[x])), std::abs(qGreen(d[x]) - qGreen(s[x])), std::abs(qBlue(d[x]) - qBlue(s[x])));
    }
    return p;
}

QImage Develop::ink(const QImage& paper, const QColor& colour) {
    auto from = flat(paper.convertToFormat(QImage::Format_RGB32));
    if (from.isNull())
        return {};
    if (const int most = std::max(from.width(), from.height()); most > 1600)
        from = scaled(from, from.size() * 1600 / most);
    const int          w = from.width(), h = from.height();
    std::vector<float> light(size_t(w) * size_t(h));
    for (int y = 0; y < h; ++y)
        for (int x = 0; x < w; ++x)
            light[size_t(y) * size_t(w) + size_t(x)] = float(qGray(row(from, y)[x]));
    // The paper is what is around: its light is not even, so ink is what is darker than its own neighbourhood.
    auto around = light;
    soften(around, w, h, 1, std::max(w, h) / 24.);
    QImage             out(w, h, QImage::Format_ARGB32);
    std::vector<float> dark(light.size());
    float              most = 0;
    for (size_t i = 0; i < light.size(); ++i)
        most = std::max(most, dark[i] = std::max(0.f, 1 - light[i] / std::max(20.f, around[i])));
    if (most < 0.12f)
        return {};                                             // an empty sheet
    const float low = most * 0.30f, high = most * 0.62f;
    QImage      mask(w, h, QImage::Format_Alpha8);
    for (int y = 0; y < h; ++y) {
        auto* d = reinterpret_cast<QRgb*>(out.scanLine(y));
        auto* m = mask.scanLine(y);
        for (int x = 0; x < w; ++x) {
            const float t = std::clamp((dark[size_t(y) * size_t(w) + size_t(x)] - low) / (high - low), 0.f, 1.f), a = t * t * (3 - 2 * t);
            m[x] = uchar(a * 255 + 0.5f);
            d[x] = qRgba(colour.red(), colour.green(), colour.blue(), m[x]);
        }
    }
    const auto box = boundsOf(mask);
    return box.width() < 4 || box.height() < 4 ? QImage() : out.copy(box.adjusted(-4, -4, 4, 4).intersected(out.rect()));
}
