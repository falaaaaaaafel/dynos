// One shape becomes another, after shell/physics/Morph.js: whatever comes out of a point is born there as a circle, and the circle
// becomes a rounded rectangle; it goes back the same way. The desktop does it so with its own menus, and here it is done for those of all
// other apps (Morphing.hpp). The same numbers in both files: tests/morph_law_test.py. Nothing in here knows Hyprland.
#pragma once

#include "Newton.hpp"

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Dynos::Morph {
    // p is how far it has come, 0 to 1. Up to BORN there is only the circle, SEED wide: it comes out of nothing about its middle. From then
    // on every edge goes the straight way from the circle to its place, and the corner stays round while the shape is small.
    inline constexpr double BORN = 0.08, SEED = 32;
    // What is on it comes when there is room for it, and is gone before the shape closes.
    inline constexpr double FROM = 0.5, UNTIL = 0.95;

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

    // How much of what is on it is seen, and how large that is: it lies in the middle of the shape and fits into it at every moment, into its
    // round corners too. From the corner of a box to the arc in it is 1 - 1/sqrt(2) of the radius along one side.
    inline constexpr double CUT = 1 - std::numbers::sqrt2 / 2;
    inline double ink(double p) {
        return smooth((p - FROM) / (UNTIL - FROM));
    }
    inline double fits(double room, double radius, double full, double corner) {
        return std::max(0.0, (room - 2 * CUT * radius) / std::max(1.0, full - 2 * CUT * corner));
    }
    inline double part(const SShape& shape, double width, double height, double corner) {
        return std::min({1.0, fits(shape.width, shape.radius, width, corner), fits(shape.height, shape.radius, height, corner)});
    }

    // ---- how it moves (Morph.qml) ----------------------------------------------------------
    // It closes as it opened, by the same spring: one that is faster takes a large thing away in two pictures, and that is a leap and no way
    // back. A large thing takes longer, but nobody waits for it.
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
        return {.spring = Newton::springOf(world, sizeOf(width, height), Newton::GEL), .start = now, .goal = 0};
    }
}
