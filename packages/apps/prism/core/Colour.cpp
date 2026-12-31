#include "Colour.hpp"

#include <QStringList>
#include <algorithm>
#include <cmath>

namespace {
    using Colour::Matrix;
    using Colour::Three;

    // CIE 1931 colour matching functions for 2 degrees, every 5 nm from 380 to 700.
    constexpr double FIRST = 380, STEP = 5;
    constexpr double OBSERVER[][3] = {
        {0.0014, 0.0000, 0.0065}, {0.0022, 0.0001, 0.0105}, {0.0042, 0.0001, 0.0201}, {0.0076, 0.0002, 0.0362}, {0.0143, 0.0004, 0.0679},
        {0.0232, 0.0006, 0.1102}, {0.0435, 0.0012, 0.2074}, {0.0776, 0.0022, 0.3713}, {0.1344, 0.0040, 0.6456}, {0.2148, 0.0073, 1.0391},
        {0.2839, 0.0116, 1.3856}, {0.3285, 0.0168, 1.6230}, {0.3483, 0.0230, 1.7471}, {0.3481, 0.0298, 1.7826}, {0.3362, 0.0380, 1.7721},
        {0.3187, 0.0480, 1.7441}, {0.2908, 0.0600, 1.6692}, {0.2511, 0.0739, 1.5281}, {0.1954, 0.0910, 1.2876}, {0.1421, 0.1126, 1.0419},
        {0.0956, 0.1390, 0.8130}, {0.0580, 0.1693, 0.6162}, {0.0320, 0.2080, 0.4652}, {0.0147, 0.2586, 0.3533}, {0.0049, 0.3230, 0.2720},
        {0.0024, 0.4073, 0.2123}, {0.0093, 0.5030, 0.1582}, {0.0291, 0.6082, 0.1117}, {0.0633, 0.7100, 0.0782}, {0.1096, 0.7932, 0.0573},
        {0.1655, 0.8620, 0.0422}, {0.2257, 0.9149, 0.0298}, {0.2904, 0.9540, 0.0203}, {0.3597, 0.9803, 0.0134}, {0.4334, 0.9950, 0.0087},
        {0.5121, 1.0000, 0.0057}, {0.5945, 0.9950, 0.0039}, {0.6784, 0.9786, 0.0027}, {0.7621, 0.9520, 0.0021}, {0.8425, 0.9154, 0.0018},
        {0.9163, 0.8700, 0.0017}, {0.9786, 0.8163, 0.0014}, {1.0263, 0.7570, 0.0011}, {1.0567, 0.6949, 0.0010}, {1.0622, 0.6310, 0.0008},
        {1.0456, 0.5668, 0.0006}, {1.0026, 0.5030, 0.0003}, {0.9384, 0.4412, 0.0002}, {0.8544, 0.3810, 0.0002}, {0.7514, 0.3210, 0.0001},
        {0.6424, 0.2650, 0.0000}, {0.5419, 0.2170, 0.0000}, {0.4479, 0.1750, 0.0000}, {0.3608, 0.1382, 0.0000}, {0.2835, 0.1070, 0.0000},
        {0.2187, 0.0816, 0.0000}, {0.1649, 0.0610, 0.0000}, {0.1212, 0.0446, 0.0000}, {0.0874, 0.0320, 0.0000}, {0.0636, 0.0232, 0.0000},
        {0.0468, 0.0170, 0.0000}, {0.0329, 0.0119, 0.0000}, {0.0227, 0.0082, 0.0000}, {0.0158, 0.0057, 0.0000}, {0.0114, 0.0041, 0.0000}};
    constexpr int COUNT = int(std::size(OBSERVER));

    constexpr Matrix TO_XYZ{{{0.4123908, 0.3575843, 0.1804808}, {0.2126390, 0.7151687, 0.0721923}, {0.0193308, 0.1191948, 0.9505322}}};
    constexpr Matrix FROM_XYZ{{{3.2409699, -1.5373832, -0.4986108}, {-0.9692436, 1.8759675, 0.0415551}, {0.0556301, -0.2039770, 1.0569715}}};
    constexpr Matrix BRADFORD{{{0.8951, 0.2664, -0.1614}, {-0.7502, 1.7135, 0.0367}, {0.0389, -0.0685, 1.0296}}};
    constexpr Matrix FROM_BRADFORD{{{0.9869929, -0.1470543, 0.1599627}, {0.4323053, 0.5183603, 0.0492912}, {-0.0085287, 0.0400428, 0.9684867}}};
    const QPointF    WHITE(0.31271, 0.32902);

    Matrix product(const Matrix& a, const Matrix& b) {
        Matrix m{};
        for (int i = 0; i < 3; ++i)
            for (int j = 0; j < 3; ++j)
                for (int k = 0; k < 3; ++k)
                    m[i][j] += a[i][k] * b[k][j];
        return m;
    }
    QPointF chroma(const Three& v) {
        const double sum = v[0] + v[1] + v[2];
        return sum > 0 ? QPointF(v[0] / sum, v[1] / sum) : WHITE;
    }
    Three of(const QPointF& xy) { return {xy.x() / xy.y(), 1, (1 - xy.x() - xy.y()) / xy.y()}; }
    double cross(const QPointF& a, const QPointF& b) { return a.x() * b.y() - a.y() * b.x(); }

    // The colour of a glowing body, and of daylight from 4000 K on (CIE 15: series D).
    QPointF glow(double t) {
        t = std::clamp(t, 1700., 25000.);
        if (t >= 4000) {
            const double x = t <= 7000 ? 0.244063 + 0.09911e3 / t + 2.9678e6 / (t * t) - 4.6070e9 / (t * t * t) : 0.237040 + 0.24748e3 / t + 1.9018e6 / (t * t) - 2.0064e9 / (t * t * t);
            return {x, -3.000 * x * x + 2.870 * x - 0.275};
        }
        // Planck's curve as Kim et al. fitted it, moved so that both parts meet at 4000 K.
        const auto planck = [](double k) {
            const double x = -0.2661239e9 / (k * k * k) - 0.2343589e6 / (k * k) + 0.8776956e3 / k + 0.179910;
            const double y = k < 2222 ? -1.1063814 * x * x * x - 1.34811020 * x * x + 2.18555832 * x - 0.20219683 : -0.9549476 * x * x * x - 1.37418593 * x * x + 2.09137015 * x - 0.16748867;
            return QPointF(x, y);
        };
        static const QPointF gap = glow(4000) - planck(4000);
        return planck(t) + gap;
    }
}

double Colour::linear(double v) { return v <= 0.04045 ? v / 12.92 : std::pow((v + 0.055) / 1.055, 2.4); }
double Colour::encoded(double v) { return v <= 0.0031308 ? v * 12.92 : 1.055 * std::pow(v, 1 / 2.4) - 0.055; }
Colour::Three Colour::times(const Matrix& m, const Three& v) {
    return {m[0][0] * v[0] + m[0][1] * v[1] + m[0][2] * v[2], m[1][0] * v[0] + m[1][1] * v[1] + m[1][2] * v[2], m[2][0] * v[0] + m[2][1] * v[1] + m[2][2] * v[2]};
}
Colour::Three Colour::xyz(const QColor& c) { return times(TO_XYZ, {linear(c.redF()), linear(c.greenF()), linear(c.blueF())}); }
double        Colour::light(const QColor& c) { return xyz(c)[1]; }
double        Colour::contrast(const QColor& a, const QColor& b) {
    const double x = light(a) + 0.05, y = light(b) + 0.05;
    return std::max(x, y) / std::min(x, y);
}

QColor Colour::fromXyz(const Three& v) {
    auto         rgb  = times(FROM_XYZ, v);
    const double grey = std::clamp(v[1], 0., 1.);
    double       keep = 1;                                     // how far from grey one may go before a channel leaves 0..1
    for (const double c : rgb) {
        if (c < 0)
            keep = std::min(keep, grey / (grey - c));
        if (c > 1 && c > grey)
            keep = std::min(keep, (1 - grey) / (c - grey));
    }
    for (double& c : rgb)
        c = encoded(std::clamp(grey + (c - grey) * keep, 0., 1.));
    return QColor::fromRgbF(float(rgb[0]), float(rgb[1]), float(rgb[2]));
}

Colour::Three Colour::oklab(const QColor& c) {
    const double r = linear(c.redF()), g = linear(c.greenF()), b = linear(c.blueF());
    const double l = std::cbrt(0.4122214708 * r + 0.5363325363 * g + 0.0514459929 * b), m = std::cbrt(0.2119034982 * r + 0.6806995451 * g + 0.1073969566 * b), s = std::cbrt(0.0883024619 * r + 0.2817188376 * g + 0.6299787005 * b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s, 0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}
Colour::Lch Colour::oklch(const QColor& c) {
    const auto   lab = oklab(c);
    const double far = std::hypot(lab[1], lab[2]), angle = std::atan2(lab[2], lab[1]) * 180 / M_PI;
    return {lab[0], far < 1e-4 ? 0 : far, far < 1e-4 ? 0 : angle < 0 ? angle + 360 : angle};
}

Colour::Three Colour::observer(double nm) {
    const double at = (nm - FIRST) / STEP;
    if (at < 0 || at > COUNT - 1)
        return {0, 0, 0};
    const int    i = std::min(int(at), COUNT - 2);
    const double t = at - i;
    Three        v{};
    for (int k = 0; k < 3; ++k)
        v[k] = OBSERVER[i][k] * (1 - t) + OBSERVER[i + 1][k] * t;
    return v;
}

Colour::Spectral Colour::spectral(const QColor& c) {
    const auto all = xyz(c);
    if (all[1] <= 0)
        return {};
    const QPointF way = chroma(all) - WHITE;
    if (std::hypot(way.x(), way.y()) < 0.004)                  // grey, as good as eight bits can say it
        return {};
    // Where does the ray white + s·way meet the edge? Between two neighbours a, b of the table: s = (a-w)×(b-a) / way×(b-a).
    const auto meet = [](const QPointF& ray, double& nm, double& far) {
        for (int i = 4; i < COUNT - 1; ++i) {                  // below 400 nm the table is too coarse to tell
            const QPointF a = chroma({OBSERVER[i][0], OBSERVER[i][1], OBSERVER[i][2]}) - WHITE, b = chroma({OBSERVER[i + 1][0], OBSERVER[i + 1][1], OBSERVER[i + 1][2]}) - WHITE, side = b - a;
            const double  d = cross(ray, side);
            if (std::abs(d) < 1e-12)
                continue;
            const double s = cross(a, side) / d, t = cross(a, ray) / d;
            if (s > 0 && t >= 0 && t <= 1) {
                nm  = FIRST + STEP * (i + t);
                far = s;
                return true;
            }
        }
        return false;
    };
    Spectral is;
    double   far = 1;
    if (meet(way, is.wavelength, far))
        is.purity = std::min(1., 1 / far);
    else if (double nothing = 1; meet(-way, is.wavelength, nothing)) {
        is.opposite = true;                                    // a purple: its own edge is the line from violet to red
        const QPointF a = chroma({OBSERVER[4][0], OBSERVER[4][1], OBSERVER[4][2]}) - WHITE, side = chroma({OBSERVER[COUNT - 1][0], OBSERVER[COUNT - 1][1], OBSERVER[COUNT - 1][2]}) - WHITE - a;
        const double  s = cross(a, side) / cross(way, side);
        is.purity       = s > 0 ? std::min(1., 1 / s) : 0;
    }
    return is;
}

QColor Colour::ofWavelength(double nm) {
    const auto   v   = observer(nm);
    const double sum = v[0] + v[1] + v[2];
    if (sum <= 0)
        return Qt::black;
    // No screen can show light of one wavelength. White is added until no part is negative, then the strongest part is full: on the line
    // from white through the colour, so the wavelength stays, and as pure as the screen comes to it. At both ends the eye sees less.
    auto         rgb  = times(FROM_XYZ, {v[0] / sum, v[1] / sum, v[2] / sum});
    const double less = std::min({0., rgb[0], rgb[1], rgb[2]});
    for (double& c : rgb) c -= less;
    const double most = std::max({rgb[0], rgb[1], rgb[2]}), dim = std::pow(std::min(1., v[1] / 0.06), 0.3);
    for (double& c : rgb) c = encoded(std::clamp(c / most * dim, 0., 1.));
    return QColor::fromRgbF(float(rgb[0]), float(rgb[1]), float(rgb[2]));
}

Colour::Matrix Colour::balance(double kelvin, double tint) {
    QPointF lamp = glow(kelvin);
    // Tint moves the lamp across its curve: more green in the lamp takes green out of the picture.
    lamp.ry() += tint * 0.03;
    static const Three day  = times(BRADFORD, of(glow(6504)));
    const auto         from = times(BRADFORD, of(lamp));
    const Matrix       gain{{{day[0] / from[0], 0, 0}, {0, day[1] / from[1], 0}, {0, 0, day[2] / from[2]}}};
    return product(FROM_XYZ, product(product(FROM_BRADFORD, product(gain, BRADFORD)), TO_XYZ));
}

QVariantMap Colour::words(const QColor& given) {
    const auto c  = given.toRgb();
    const auto h  = c.toHsl();
    const auto o  = oklch(c);
    const auto s  = spectral(c);
    const auto pc = [](double v) { return QString::number(std::lround(v * 100)) + '%'; };
    const auto on = [&](const QColor& other) { return QString::number(contrast(c, other), 'f', 1) + ":1"; };
    return {{"colour", c},
            {"hex", c.name().toUpper()},
            {"rgb", QStringLiteral("rgb(%1, %2, %3)").arg(c.red()).arg(c.green()).arg(c.blue())},
            {"hsl", QStringLiteral("hsl(%1, %2, %3)").arg(std::max(0, h.hslHue())).arg(pc(h.hslSaturationF()), pc(h.lightnessF()))},
            {"oklch", QStringLiteral("oklch(%1 %2 %3)").arg(QString::number(o.l, 'f', 3), QString::number(o.c, 'f', 3), QString::number(o.h, 'f', 1))},
            {"onWhite", on(Qt::white)},
            {"onBlack", on(Qt::black)},
            {"wavelength", s.wavelength},
            {"opposite", s.opposite},
            {"purity", s.purity},
            {"spectral", s.wavelength <= 0 ? QStringLiteral("None (gray)") : (s.opposite ? QStringLiteral("Purple, complement of %1 nm") : QStringLiteral("%1 nm")).arg(std::lround(s.wavelength)) + QStringLiteral(", %1 purity").arg(pc(s.purity))}};
}
