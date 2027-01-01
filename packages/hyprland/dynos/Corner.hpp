// The corner of a window, after shell/look/Corner.js. A corner of 32 px takes as much off as a quarter circle of 32 px does,
// measured along the diagonal, but it bends as |x|^n + |y|^n = 1: it leaves the side without a break, as on an iPhone.
// For that it has to begin further from the corner than 32 px. Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <algorithm>
#include <cmath>

namespace Dynos {
    // A small window is as round as an app icon and no rounder: 22.4 % of its shorter side.
    inline constexpr double CORNER_SHARE = 0.224;

    // How many times its radius the corner is long. A quarter circle: 1.
    inline double cornerReach(double power) {
        return (1 - std::sqrt(0.5)) / (1 - std::pow(2.0, -1.0 / std::max(power, 1.0)));
    }

    inline double cornerOf(double radius, double power, double width, double height) {
        const double SHORTER = std::min(width, height);
        return std::min(radius, SHORTER > 0 ? CORNER_SHARE * SHORTER : radius) * cornerReach(power);
    }

    // How a corner of `radius` bends on a thing whose shorter side is `small`: round ends are half circles, everything else has the
    // smoothest corner. What becomes the one out of the other (Morph.hpp) bends that way little by little (powerOf in Corner.js).
    inline constexpr double SMOOTHEST = 3.022, ROUND = 2 * 0.419;
    inline double           cornerPower(double radius, double small) {
        return 2 + (SMOOTHEST - 2) * std::clamp((small - 1 - 2 * radius) / ((1 - ROUND) * std::max(small, 1e-9)), 0.0, 1.0);
    }

    // A menu, wherever it comes from (shapes.css says the same to GTK).
    inline constexpr double MENU = 12;

    // How far a box has to stay away from both sides so that the corner takes nothing off it: where the curve crosses the
    // diagonal, r·(1 − √½) for a corner as deep as a circle of r.
    inline double cornerRoom(double reach, double power) {
        return reach * (1 - std::pow(2.0, -1.0 / std::max(power, 1.0)));
    }

    // The bar above a window and its three lights, from the corner of 32 px by the golden ratio (shell/look/Corner.js, 5).
    inline constexpr double GOLD = 1.6180339887498949;
    consteval int golden(double share) {
        return 2 * static_cast<int>(32 * share / 2 + 0.5);
    }
    inline constexpr int BAR = golden(GOLD), SIDE = golden(1 / GOLD), LIGHT = golden(1 / GOLD / GOLD), GAP = golden(1 / GOLD / GOLD / GOLD);
    inline constexpr int RIM = GAP; // the glass beside the sheet of a window (Corner.js)
    static_assert(BAR == 52 && SIDE == 20 && LIGHT == 12 && GAP == 8 && 2 * SIDE + LIGHT == BAR);

    // How far such a corner of the length `reach` comes in from the side, `down` from the top.
    inline double cornerInset(double reach, double power, double down) {
        const double UP = std::clamp((reach - down) / std::max(reach, 1e-9), 0.0, 1.0);
        return reach * (1 - std::pow(1 - std::pow(UP, power), 1 / power));
    }

    // One direction of a window that has to stay in the free part of the screen: it moves first, and only what is longer than
    // that part gets shorter.
    struct Span {
        double at = 0, length = 0;
    };
    inline Span fitted(Span window, Span free) {
        const double LENGTH = std::min(window.length, free.length);
        return {std::clamp(window.at, free.at, free.at + free.length - LENGTH), LENGTH};
    }
}
