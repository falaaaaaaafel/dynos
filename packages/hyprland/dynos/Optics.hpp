// Liquid glass, worked out. A pane is a drop of liquid that lies on a level surface: surface tension pulls it
// round, gravity pulls it flat (Young-Laplace). So a small button is a dome and works as a lens, a large panel is
// level with a curved edge, and the measures of both follow from one material. Where gravity is weaker, panes are thicker.
#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace Newton {
    // The material: how thick a wide pane is on Earth (logical pixels), and the angle at which its edge meets the
    // surface below it.
    inline constexpr double PANE  = 15;
    inline constexpr double ANGLE = 68 * std::numbers::pi / 180;

    // Balance of surface tension and gravity: how far the edge is felt. A wide pane is 2·l·sin(ANGLE/2) thick.
    // The edge of a large pane with a large corner is wider than that of a menu: up to WIDEST times, for a window. It is as if that pane
    // were of a liquid with more tension. `deep`: its corner as the radius of a circle that is as deep.
    inline constexpr double WIDEST = 1.8, LARGE = 32, MENU = 12;
    inline double wideOf(double deep) {
        return 1 + (WIDEST - 1) * std::clamp((deep - MENU) / (LARGE - MENU), 0.0, 1.0);
    }
    inline double capillary(double gravity, double wide = 1) {
        return wide * PANE / (2 * std::sin(ANGLE / 2)) * std::sqrt(9.80665 / std::max(gravity, 0.05));
    }

    // From the edge inwards: how steep the surface is and how thick the glass. Entry i is at reach·(i/31)², so the
    // steep edge gets most of them.
    struct SPane {
        static constexpr int                 N = 32;
        double                               reach = 0;
        std::array<std::pair<float, float>, N> at{}; // {slope in radians, thickness}
        double                               thickness = 0;

        std::pair<double, double>            operator()(double depth) const {
            const double T = std::sqrt(std::clamp(depth / reach, 0.0, 1.0)) * (N - 1);
            const int    I = std::min(static_cast<int>(T), N - 2);
            const double F = T - I;
            return {at[I].first * (1 - F) + at[I + 1].first * F, at[I].second * (1 - F) + at[I + 1].second * F};
        }
    };

    // The cross-section of a drop of the half width `half`: from its top, x' = cos φ, z' = sin φ, φ' = k + z/l².
    // Its curvature k at the top is what makes it `half` wide where φ reaches ANGLE.
    inline SPane paneOf(double half, double gravity, double wide = 1) {
        const double L = capillary(gravity, wide);
        SPane        pane;
        pane.reach = std::min(std::max(half, 1.0), 8 * L); // further in it is level to a hundredth of a pixel

        struct SPoint { double x = 0, z = 0, phi = 0; };
        const double STEP = std::min(L, pane.reach) / 30;
        const auto   slope = [&](const SPoint& p, double k) { return SPoint{std::cos(p.phi), std::sin(p.phi), k + p.z / (L * L)}; };
        const auto   next  = [&](const SPoint& p, double k, double h) {
            const auto add = [](const SPoint& a, const SPoint& b, double f) { return SPoint{a.x + b.x * f, a.z + b.z * f, a.phi + b.phi * f}; };
            const auto A = slope(p, k), B = slope(add(p, A, h / 2), k), C = slope(add(p, B, h / 2), k), D = slope(add(p, C, h), k);
            return SPoint{p.x + (A.x + 2 * B.x + 2 * C.x + D.x) * h / 6, p.z + (A.z + 2 * B.z + 2 * C.z + D.z) * h / 6, p.phi + (A.phi + 2 * B.phi + 2 * C.phi + D.phi) * h / 6};
        };
        const auto fall = [&](double k, auto&& each) {
            SPoint p;
            while (true) {
                each(p);
                auto q = next(p, k, STEP);
                if (q.phi >= ANGLE) { // the edge lies between p and q
                    double from = 0, to = STEP;
                    for (int i = 0; i < 24; ++i) {
                        const double M = (from + to) / 2;
                        (next(p, k, M).phi < ANGLE ? from : to) = M;
                    }
                    q = next(p, k, to);
                    each(q);
                    return q;
                }
                p = q;
                if (p.x > 2 * pane.reach)
                    return p;
            }
        };

        // Rounder at the top is narrower. Between nearly level and rounder than a ball of this size.
        double low = std::log(1e-9 / L), high = std::log(4 / pane.reach + 4 / L);
        for (int i = 0; i < 30; ++i) {
            const double M = (low + high) / 2;
            (fall(std::exp(M), [](const SPoint&) {}).x > pane.reach ? low : high) = M;
        }
        const double K    = std::exp(high);
        const auto   EDGE = fall(K, [](const SPoint&) {});
        pane.thickness    = EDGE.z;

        int    i = SPane::N - 1;
        SPoint before;
        fall(K, [&](const SPoint& p) {
            for (; i >= 0; --i) {
                const double T = static_cast<double>(i) / (SPane::N - 1), X = EDGE.x - pane.reach * T * T;
                if (X > p.x)
                    break;
                const double F = p.x > before.x ? std::clamp((X - before.x) / (p.x - before.x), 0.0, 1.0) : 1;
                pane.at[i]     = {static_cast<float>(before.phi + (p.phi - before.phi) * F), static_cast<float>(EDGE.z - before.z - (p.z - before.z) * F)};
            }
            before = p;
        });
        for (; i >= 0; --i) // the edge itself, when rounding left it out
            pane.at[i] = {static_cast<float>(ANGLE), 0.F};
        return pane;
    }

    // ---- light ---------------------------------------------------------------------------
    // Crown glass (Schott BK7) at 656, 546 and 486 nm: blue is bent a little more than red.
    inline constexpr std::array<double, 3> INDEX = {1.5143, 1.5187, 1.5224};

    // Looking straight down on a surface with this slope: how far inwards the light comes from, through `thick` of glass
    // and then `gap` of air (Snell, twice).
    inline double bend(double slope, double thick, double gap, double index) {
        const double IN = slope - std::asin(std::sin(slope) / index), OUT = std::asin(std::min(1.0, index * std::sin(IN)));
        return thick * std::tan(IN) + gap * std::tan(OUT);
    }

    // How much of the light is thrown back (Fresnel, both polarisations).
    inline double mirror(double slope, double index) {
        const double C = std::cos(slope), S = std::sin(slope) / index, T = std::sqrt(1 - S * S), A = (C - index * T) / (C + index * T), B = (index * C - T) / (index * C + T);
        return (A * A + B * B) / 2;
    }

    // How much veil the glass needs so that text can be read: `behind` is the light that comes through, `text` and `body`
    // are the light of the text and of the veil (all as in WCAG 2, 0..1). The contrast is then at least `contrast`.
    inline double veil(double behind, double text, double body, double contrast) {
        const double GOAL = body > text ? contrast * (text + 0.05) - 0.05 : (text + 0.05) / contrast - 0.05;
        const bool   ENOUGH = body > text ? behind >= GOAL : behind <= GOAL;
        return ENOUGH ? 0 : std::clamp((GOAL - behind) / (body - behind), 0.0, 1.0);
    }
}
