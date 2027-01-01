// Windows in parts of the screen: halves, quarters, thirds, all of it. A window gets there by a shortcut, by a menu, or carried
// to an edge of the screen; then a pane of glass below it shows the place first. Each remembers how large it was before.
#pragma once

#include "PartLaw.hpp"
#include "../desktop/DesktopTypes.hpp"
#include "../helpers/math/Math.hpp"
#include "../layout/target/Target.hpp"

#include <optional>

namespace Render {
    class CRenderContext;
}

namespace Dynos {
    void                place(PHLWINDOW window, const SArea& part);
    bool                placeBack(PHLWINDOW window);   // as it was before; false when it is in no part
    void                zoom(PHLWINDOW window);        // all of the free screen, and back
    void                zoomLater(PHLWINDOW window, bool opens = false); // once a new window has its bar, or a press of its bar is over

    CBox                usualBox(PHLWINDOW window);    // where it is, or was before it went into a half or a quarter

    void                edges(bool on);                // whether an edge of the screen asks for a part at all

    // From the drag controller of Hyprland and Throw.cpp.
    std::optional<CBox> takenFromPart(PHLWINDOW window, const Vector2D& pointer); // where it goes when somebody carries it away
    void                follow(SP<Layout::ITarget> target);                         // the pointer at once, its size on its spring
    void                carried(PHLWINDOW window, const Vector2D& pointer);
    bool                putDown(PHLWINDOW window);     // true when it went into a part
    // One edge of a window in a part moves the edges of its neighbours (PlacesLaw.hpp): what the window may have of `wanted`.
    CBox                stretch(PHLWINDOW window, const CBox& wanted);
    void                stretched(PHLWINDOW window);   // the hand lets go

    // A shortcut makes it larger or smaller, by so much; its neighbours in other parts follow.
    CBox                grow(PHLWINDOW window, const Vector2D& by);

    void                drawPart(Render::CRenderContext& ctx, PHLWINDOW window, PHLMONITOR monitor); // just below the window
    void                tickPart();
    void                stopParts();
}
