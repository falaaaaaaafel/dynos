#include "Glass.hpp"

#include <algorithm>

using namespace Dynos;

// A rounded box is a pile of rows. The first row that is as wide as the whole ends the corner. Several
// boxes side by side have no such row at the start or the end, and share one shape: that of all of them.
std::optional<SPanel> Dynos::panelIn(const CRegion& region) {
    const auto ROWS = region.getRects();
    if (ROWS.empty())
        return std::nullopt;

    const auto ALL    = region.copy().getExtents();
    double     radius = 0;
    for (const auto& row : ROWS) {
        if (row.x1 <= ALL.x && row.x2 >= ALL.x + ALL.w) {
            radius = row.y1 - ALL.y;
            break;
        }
    }
    return SPanel{.box = ALL, .radius = std::min(radius, std::min(ALL.w, ALL.h) / 2)};
}

std::optional<Render::SBlurShape> Dynos::glassOf(const CRegion& region, const CBox& surface, double scale) {
    const auto PANEL = panelIn(region);
    if (!PANEL)
        return std::nullopt;
    auto box = PANEL->box;
    box.scale(scale).translate(surface.pos());
    return Render::SBlurShape{.box = box, .radius = static_cast<float>(PANEL->radius * scale), .roundingPower = 2.F};
}
