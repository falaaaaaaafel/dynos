// Liquid glass for the panels of a shell. Hyprland's glass bends light at the edge of a surface, and a surface of a
// shell is a plain rectangle with a rounded panel somewhere in it. The panel says where it is (ext-background-effect),
// so its edge can be found there. Its shape and its light are worked out in Optics.hpp and liquidglass.glsl.
#pragma once

#include "../helpers/memory/Memory.hpp"
#include "../helpers/math/Math.hpp"
#include "../render/blur/Provider.hpp"

#include <algorithm>
#include <optional>
#include <string>

class CShader;
class CWLSurfaceResource;
namespace Render {
    class CRenderContext;
    class ITexture;
}

namespace Dynos {
    // `region`: where the panel wants glass, in its own coordinates. To give the radius of its corners exactly, a panel
    // leaves out that many pixels at both ends of its top row, and only there. One that fades leaves out some at both ends of its bottom row
    // too: one of FADES for each step that is missing.
    struct SPanel {
        CBox   box;
        double radius = 0, there = 1;
    };
    inline constexpr int              FADES = 24;
    std::optional<SPanel>             panelIn(const CRegion& region);
    // A panel may hold several panes, as the island and what stands beside it: boxes that do not touch each other.
    std::vector<CRegion>              panesIn(const CRegion& region);
    std::optional<Render::SBlurShape> glassOf(const CRegion& region, const CBox& surface, double scale);

    // Where a surface wants glass. A panel says it. A menu of an app comes with its shadow around it and only says where it is
    // itself: the glass ends there too, or it would show around the menu as a second one.
    CRegion                           glassRegion(SP<CWLSurfaceResource> surface);

    // The glass draws what is beside the pane as it was, so it is cut out as a box and its round edge is smooth.
    CRegion                           glassArea(const CRegion& region);

    // How the glass looks: `name` is the namespace of a panel, "window" or "default".
    struct SGlassLook {
        bool  dark     = false;
        float clear    = 0.8F; // 0: like milk or smoke, 1: like a window pane, 1.1: nothing of its own colour
        float contrast = 7.F;  // of the text on it (WCAG 2), whatever is behind; 1: there is no text on it
        float shine    = 1.F;
        float bend     = 1.F;  // how much its edge bends what is behind: how far it moves that, as a part of GLASS_MOVES. 0: level up to its edge, for glass that is only a part of a window
        float blur     = 0.25F; // how soft the glass makes what is behind it. 0: not at all, 1: as a Gaussian of 8 logical pixels
        float cards    = 0.F;  // how soft it is below a card that lies on it, if that is more: what is behind is then not read together with the card
        bool  operator==(const SGlassLook&) const = default;
    };
    void                              setGlassLook(const std::string& name, const SGlassLook& look);
    void                              glassBelongsTo(const std::string& name); // the next pane that is drawn
    const SGlassLook&                 glassLook();                               // and how it looks
    void                              bindGlass(Render::CRenderContext& ctx, WP<CShader> shader, const Render::SBlurShape& shape, const SGlassLook& look);

    // How far from the edge of a pane of the half width `half` its surface is steeper than `slope`, in logical pixels. Nothing: everywhere.
    double                            wideOf(double radius, double power); // how much wider than usual the bent edge is (Optics.hpp); in logical pixels
    std::optional<double>             steepUntil(double half, double wide, float slope);
    inline constexpr float            GLASS_MOVES = 72; // the farthest that light is moved or mirrored, in logical pixels: at the rim of a large pane (liquidglass.glsl)
    inline constexpr float            GLASS_ZONE  = 46; // how far from the rim it is moved at all there
    inline double                     movesOf(double half) { return GLASS_MOVES * std::clamp(half / GLASS_ZONE, 0.0, 1.0); } // and in a pane of this half width
    inline constexpr float            GLASS_REACH = GLASS_MOVES + 2;
}
