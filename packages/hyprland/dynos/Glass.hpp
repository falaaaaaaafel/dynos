// The glass of a panel ends where the panel does. Hyprland's glass bends light at the edge of a surface, and
// a surface of a shell is a plain rectangle with a rounded panel somewhere in it. The panel says where it is
// (ext-background-effect), so its edge can be found there.
#pragma once

#include "../helpers/math/Math.hpp"
#include "../render/blur/Provider.hpp"

#include <optional>

namespace Dynos {
    // `region`: where the panel wants glass, in its own coordinates.
    struct SPanel {
        CBox   box;
        double radius = 0;
    };
    std::optional<SPanel>             panelIn(const CRegion& region);

    std::optional<Render::SBlurShape> glassOf(const CRegion& region, const CBox& surface, double scale);
}
