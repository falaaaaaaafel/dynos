// Which part of the screen a window is given, and how large it is there. Plain numbers in logical pixels, so that it can be
// tested alone (tests/part-test.cpp).
#pragma once

#include <algorithm>
#include <optional>

namespace Dynos {
    struct SArea {
        double x = 0, y = 0, w = 0, h = 0;
        bool   operator==(const SArea&) const = default;
    };

    constexpr double     PART_GAP    = 6;       // between two windows, and to the island, the Dock and the edges
    constexpr double     PART_REACH  = 2;       // the pointer has to push against the edge
    constexpr double     PART_CORNER = 1.0 / 6; // of the shorter side of the screen: so far from its corners an edge means a quarter
    constexpr double     PART_DWELL  = 0.12;    // s at the edge until it is meant. A window that is thrown comes past it more quickly.
    inline constexpr SArea PART_ALL  = {0, 0, 1, 1};

    // What the pointer asks for with a window in its hand, as parts of the screen: the sides are halves, the corners quarters
    // and the top is all of it. The bottom belongs to the Dock.
    inline std::optional<SArea> partAt(double x, double y, const SArea& screen) {
        const double LEFT = x - screen.x, RIGHT = screen.x + screen.w - x, UP = y - screen.y, DOWN = screen.y + screen.h - y;
        if (LEFT < 0 || RIGHT < 0 || UP < 0 || DOWN < 0)
            return std::nullopt;
        const double CORNER = PART_CORNER * std::min(screen.w, screen.h);
        const bool   SIDE = std::min(LEFT, RIGHT) <= PART_REACH, TOP = UP <= PART_REACH;
        const double HALF = LEFT < RIGHT ? 0 : 0.5;
        if (SIDE && DOWN < CORNER)
            return SArea{HALF, 0.5, 0.5, 0.5};
        if ((SIDE && UP < CORNER) || (TOP && std::min(LEFT, RIGHT) < CORNER))
            return SArea{HALF, 0, 0.5, 0.5};
        if (SIDE)
            return SArea{HALF, 0, 0.5, 1};
        if (TOP)
            return PART_ALL;
        return std::nullopt;
    }

    // Where that is. `free`: what the island and the Dock leave. Two parts beside each other are PART_GAP apart, and so is each
    // of them from the edge.
    inline SArea areaOf(const SArea& part, const SArea& free) {
        const double WIDE = free.w - PART_GAP, HIGH = free.h - PART_GAP;
        return {free.x + PART_GAP + WIDE * part.x, free.y + PART_GAP + HIGH * part.y, WIDE * part.w - PART_GAP, HIGH * part.h - PART_GAP};
    }

    // An app may be unable to be that small or that large. A small one stands in the middle of its part; a large one begins at
    // its part, and comes back as far as the screen needs it to.
    inline void settle(double& at, double& length, double least, double most, double from, double to) {
        const double WANTED = length;
        length              = std::max(std::min(length, most), least);
        if (length < WANTED)
            at += (WANTED - length) / 2;
        else if (length > WANTED)
            at = std::max(from, std::min(at, to - length));
    }

    // Carried away from its part, a window is as large as it was before. The pointer keeps its share of the width, so it still
    // holds the bar, and its distance from the top.
    inline SArea carriedAway(double x, double y, const SArea& now, double width, double height) {
        const double SHARE = now.w > 0 ? std::clamp((x - now.x) / now.w, 0.0, 1.0) : 0.5;
        return {x - SHARE * width, y - std::clamp(y - now.y, 0.0, height - 1), width, height};
    }
}
