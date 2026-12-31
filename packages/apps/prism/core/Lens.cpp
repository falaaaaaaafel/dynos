#include "Lens.hpp"

#include <algorithm>
#include <cmath>

namespace {
    // The lens is a cap of the ball and no more: at its rim the light meets it at RIM.
    constexpr double RIM = 0.90;                               // sin of the angle there: 64 degrees
}

Lens::Lens(double power) : m_power(std::clamp(power, 1.1, 8.)) {
    // Close to the axis all sines are their angles: r' = r - (r/R)·(n-1)/n·t - (r/R)·(n-1)·h with t the thickness, so the
    // height for a wanted 1/power = r'/r follows at once.
    const double ball = 1 / RIM, thick = ball - std::sqrt(ball * ball - 1);
    m_height          = std::max(0., (1 - 1 / m_power - thick / ball * (INDEX - 1) / INDEX) * ball / (INDEX - 1));
    constexpr int N   = 256;
    m_table.resize(N + 1);
    for (int i = 0; i <= N; ++i)
        m_table[size_t(i)] = trace(double(i) / N);
    m_reach = 0.02;
    for (const double at : m_table)
        m_reach = std::max(m_reach, std::abs(at));
}

double Lens::trace(double r) const {
    const double ball = 1 / RIM, a = std::asin(r / ball), b = std::asin(std::sin(a) / INDEX), down = std::sqrt(ball * ball - r * r) - std::sqrt(ball * ball - 1);
    const double inside = r - down * std::tan(a - b), sine = INDEX * std::sin(a - b);
    // Past 90 degrees nothing leaves the glass any more; the rim of a real lens is dark or mirrors, ours keeps its last ray.
    return inside - m_height * std::tan(std::asin(std::min(sine, 0.995)));
}

double Lens::lands(double r) const {
    const double at = std::clamp(r, 0., 1.) * double(m_table.size() - 1);
    const auto   i  = std::min(size_t(at), m_table.size() - 2);
    return m_table[i] + (m_table[i + 1] - m_table[i]) * (at - double(i));
}

QImage Lens::look(const QImage& given, double reach, int size) const {
    QImage out(size, size, QImage::Format_ARGB32_Premultiplied);
    out.fill(Qt::transparent);
    if (given.isNull() || size < 2)
        return out;
    const QImage sharp  = given.convertToFormat(QImage::Format_ARGB32_Premultiplied);
    const double half   = size / 2., cx = sharp.width() / 2., cy = sharp.height() / 2., scale = std::min(cx, cy) / reach;
    const auto*  pixels = reinterpret_cast<const QRgb*>(sharp.constBits());
    const auto   line   = sharp.bytesPerLine() / 4;
    const auto   at     = [&](int x, int y) { return pixels[std::clamp(y, 0, sharp.height() - 1) * line + std::clamp(x, 0, sharp.width() - 1)]; };
    for (int y = 0; y < size; ++y) {
        auto* row = reinterpret_cast<QRgb*>(out.scanLine(y));
        for (int x = 0; x < size; ++x) {
            const double dx = (x + 0.5 - half) / half, dy = (y + 0.5 - half) / half, r = std::hypot(dx, dy);
            if (r > 1 + 1 / half)
                continue;
            const double to = r > 1e-6 ? lands(r) / r : 1 / m_power, u = cx + dx * to * scale - 0.5, v = cy + dy * to * scale - 0.5;
            const int    ix = int(std::floor(u)), iy = int(std::floor(v));
            const double fx = u - ix, fy = v - iy;
            const QRgb   p[4] = {at(ix, iy), at(ix + 1, iy), at(ix, iy + 1), at(ix + 1, iy + 1)};
            const double w[4] = {(1 - fx) * (1 - fy), fx * (1 - fy), (1 - fx) * fy, fx * fy};
            double       c[4] = {0, 0, 0, 0};
            for (int k = 0; k < 4; ++k) {
                c[0] += w[k] * qRed(p[k]);
                c[1] += w[k] * qGreen(p[k]);
                c[2] += w[k] * qBlue(p[k]);
                c[3] += w[k] * qAlpha(p[k]);
            }
            const double edge = std::clamp((1 - r) * half + 0.5, 0., 1.); // the rim without steps
            row[x]            = qRgba(int(c[0] * edge + 0.5), int(c[1] * edge + 0.5), int(c[2] * edge + 0.5), int(c[3] * edge + 0.5));
        }
    }
    return out;
}
