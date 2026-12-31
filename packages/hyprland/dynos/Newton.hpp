// The physics of dynOS. Everything that moves obeys the same few laws, with the same constants, here and in
// Newton.js of the desktop. Every movement is a formula of time, solved exactly, so it does not depend on
// how many frames were drawn. Lengths are logical pixels, times seconds.
#pragma once

#include <algorithm>
#include <cmath>

namespace Newton {
    // The desktop is a world of its own size: an icon of the Dock (56 px) is 40 cm wide.
    constexpr double METRE = 140;

    struct SWorld {
        double gravity     = 9.80665; // m/s². The Moon has 1.62, Mars 3.72, Jupiter 24.79.
        double friction    = 0.35;    // of a window on the desktop (Coulomb)
        double film        = 0.16;    // s. The desktop is wet: a film of liquid slows a window down (Stokes)
        double restitution = 0.45;    // speed that is left after hitting an edge
        double amount      = 1;       // 0: calm, nothing slides or swings over. 1: as in the world outside.
        double tempo       = 1.6;     // how much quicker than there large things are

        double g() const {
            return gravity * METRE;
        }
    };

    // ---- a thing on a spring: m·x'' + c·x' + k·x = 0 --------------------------------------
    // What it is made of: how soft (its period next to that of a pendulum of its own size) and how much it swings.
    struct SMaterial {
        double softness = 1;
        double damping  = 1; // ζ. Below 1 it goes past its goal and comes back.
    };
    constexpr SMaterial GLASS = {0.36, 1}, GEL = {0.5, 1}, RUBBER = {0.7, 0.9}, STEEL = {0.3, 1}; // as in Newton.js

    struct SState {
        double x = 0, v = 0;
    };

    struct SSpring {
        double omega = 20; // 1/s, without damping
        double zeta  = 1;

        // Where it is after t, when it started at `from` with its goal at 0.
        SState at(SState from, double t) const {
            const double X = from.x, V = from.v, W = omega, Z = zeta;
            if (Z < 1 - 1e-6) {
                const double D = W * std::sqrt(1 - Z * Z), E = std::exp(-Z * W * t), B = (V + Z * W * X) / D, C = std::cos(D * t), S = std::sin(D * t);
                return {E * (X * C + B * S), E * ((B * D - Z * W * X) * C - (X * D + Z * W * B) * S)};
            }
            if (Z < 1 + 1e-6) {
                const double E = std::exp(-W * t), B = V + W * X;
                return {E * (X + B * t), E * (B - W * (X + B * t))};
            }
            const double R = W * std::sqrt(Z * Z - 1), P = -Z * W + R, Q = -Z * W - R, A = (V - Q * X) / (P - Q), B = X - A;
            return {A * std::exp(P * t) + B * std::exp(Q * t), A * P * std::exp(P * t) + B * Q * std::exp(Q * t)};
        }
    };

    // Large things are slow and small ones quick, both by the root of their size: so do pendulums, falling
    // stones and walking animals. The mass goes with the area, the pull of the springs with the edge they hold.
    // On a desk nobody wants to wait for the large ones: `tempo` makes them quicker, up to QUICK·tempo (Newton.js says why there).
    constexpr double QUICK = 23;
    inline SSpring springOf(const SWorld& world, double size, const SMaterial& material) {
        const double PERIOD = material.softness * std::sqrt(std::max(size, 1.0) / world.g());
        const double OWN    = 2 * M_PI / PERIOD;
        return {.omega = std::min(OWN * world.tempo, std::max(OWN, QUICK * world.tempo)), .zeta = 1 - (1 - material.damping) * std::clamp(world.amount, 0.0, 1.0)};
    }

    // Mass of a pane of glass, in kg: 2.5 per m² for each mm, and it is 4 mm thick.
    inline double massOf(double width, double height) {
        return 10 * width * height / (METRE * METRE);
    }

    // ---- a thing that slides: v' = −μg − v/τ -----------------------------------------------
    struct SSlide {
        double speed = 0;    // at the start, forwards
        double push  = 0;    // μg
        double tau   = 0.16;

        double ends() const {
            return speed <= 0 ? 0 : tau * std::log1p(speed / (push * tau));
        }
        SState at(double t) const {
            t              = std::clamp(t, 0.0, ends());
            const double E = std::exp(-t / tau), F = speed + push * tau;
            return {F * tau * (1 - E) - push * tau * t, F * E - push * tau};
        }
        double length() const {
            return at(ends()).x;
        }
    };
    inline SSlide slideOf(const SWorld& world, double speed) {
        return {.speed = speed, .push = world.friction * world.g(), .tau = world.film};
    }

    // ---- a thing that falls and bounces ----------------------------------------------------
    // Speed that brings a thing up to `height`.
    inline double jumpTo(const SWorld& world, double height) {
        return std::sqrt(2 * world.g() * std::max(height, 0.0));
    }
}
