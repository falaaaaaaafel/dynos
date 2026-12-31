// One shape becomes another, after shell/physics/Morph.js: whatever comes out of a point is born there as a circle, and the circle
// becomes a rounded rectangle; it goes back the same way. The desktop does it so with its own menus, and here it is done for those of all
// other apps (Morphing.hpp). The same numbers in both files: tests/morph_law_test.py. Nothing in here knows Hyprland.
#pragma once

#include "Newton.hpp"

#include <algorithm>
#include <cmath>

namespace Dynos::Morph {
    // p is how far it has come, 0 to 1. Up to BORN there is only the circle, SEED wide: it comes out of nothing about its middle. From then
    // on every edge goes the straight way from the circle to its place, and the corner stays round while the shape is small.
    inline constexpr double BORN = 0.08, SEED = 32;
    // What is on it comes when there is room for it, and is gone before the shape closes.
    inline constexpr double FROM = 0.6, UNTIL = 0.95;

    struct SShape {
        double x = 0, y = 0, width = 0, height = 0, radius = 0;
    };

    inline double between(double a, double b, double p) {
        return a + (b - a) * p;
    }
    inline double smooth(double t) {
        t = std::clamp(t, 0.0, 1.0);
        return t * t * (3 - 2 * t);
    }

    // `width`, `height`: of the finished shape with corners of the radius `corner`. The circle, `size` wide, has its middle at x, y, seen from
    // the upper left corner of the finished shape.
    inline SShape at(double p, double width, double height, double corner, double x, double y, double size = SEED) {
        const double Q = std::clamp((p - BORN) / (1 - BORN), 0.0, 1.0), S = std::max(0.0, size) * std::clamp(p / BORN, 0.0, 1.0);
        const double W = between(S, width, Q), H = between(S, height, Q);
        return {between(x - S / 2, 0, Q), between(y - S / 2, 0, Q), W, H, std::min({between(std::min(W, H) / 2, corner, Q * Q), W / 2, H / 2})};
    }

    // How much of what is on it is seen, and how large that is: it fits into the shape at every moment, in the middle of it.
    inline double ink(double p) {
        return smooth((p - FROM) / (UNTIL - FROM));
    }
    inline double part(const SShape& shape, double width, double height) {
        return std::min(shape.width / std::max(1.0, width), shape.height / std::max(1.0, height));
    }

    // ---- how it moves (Morph.qml) ----------------------------------------------------------
    // It opens so that the eye can follow, and is out of the way sooner. A large thing takes longer, but nobody waits for it.
    inline constexpr double SMALLEST = 160, LARGEST = 420, FINE = 0.0004;

    struct SWay {
        Newton::SSpring spring;
        Newton::SState  start; // from where, and how fast already
        double          goal = 1;

        Newton::SState  at(double t) const {
            const auto NOW = spring.at({start.x - goal, start.v}, t);
            return {NOW.x + goal, NOW.v};
        }
        // Until it is there.
        double lasts() const {
            double t = 0;
            for (const double STEP = 0.1 / spring.omega; t < 2 && (std::abs(at(t).x - goal) > FINE || std::abs(at(t).v) > FINE * spring.omega); t += STEP)
                ;
            return t;
        }
    };
    inline double sizeOf(double width, double height) {
        return std::clamp(std::max(width, height), SMALLEST, LARGEST);
    }
    // The first picture is the circle, and not nothing.
    inline SWay opening(const Newton::SWorld& world, double width, double height) {
        return {.spring = Newton::springOf(world, sizeOf(width, height), Newton::GEL), .start = {BORN, 0}, .goal = 1};
    }
    inline SWay closing(const Newton::SWorld& world, double width, double height, const Newton::SState& now) {
        return {.spring = Newton::springOf(world, sizeOf(width, height), Newton::STEEL), .start = now, .goal = 0};
    }
}
