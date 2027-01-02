// The numbers of the overview (Overview.hpp), for the compositor and its test. The shell has the same AIR (shell/mission/Portrait.js).
#pragma once

#include <hyprutils/math/Vector2D.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace Dynos {
    struct COverviewLaw {
        using Vector2D = Hyprutils::Math::Vector2D;

        // ---- the end ----
        static constexpr double SECONDS = 0.16;
        // How much of the picture is there after so many seconds. It starts and ends softly.
        static double there(double passed) {
            return 0.5 + 0.5 * std::cos(std::numbers::pi * std::clamp(passed / SECONDS, 0.0, 1.0));
        }

        // ---- a portrait ----
        // So much is around the window, for its shadow: that reaches 36 to each side and lies 9 lower.
        static constexpr double AIR = 48;
        static double           air(double scale) {
            return std::round(AIR * scale);
        }
        // Whole pixels, and the window begins at the same place in each.
        static Vector2D from(const Vector2D& window, double scale) {
            return Vector2D{std::round(window.x * scale), std::round(window.y * scale)} - Vector2D{air(scale), air(scale)};
        }
        static Vector2D size(const Vector2D& window, double scale) {
            return Vector2D{std::round(window.x * scale), std::round(window.y * scale)} + Vector2D{air(scale), air(scale)} * 2;
        }
    };
}
