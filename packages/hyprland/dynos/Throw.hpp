// Windows have mass: let go of one while it moves, and it slides on, slowed by friction, and bounces off the
// edges of the screen. And a large window is heavier on its springs than a small one.
#pragma once

#include "Newton.hpp"
#include "../desktop/DesktopTypes.hpp"
#include "../helpers/math/Math.hpp"

#include <hyprutils/animation/AnimationConfig.hpp>

#include <string>

namespace Dynos {
    Newton::SWorld& world();

    // From the drag controller of Hyprland.
    void            windowGrabbed(PHLWINDOW window);
    void            windowDragged(PHLWINDOW window);
    void            windowReleased(PHLWINDOW window);
    void            windowPlaced(PHLWINDOW window);      // moved or resized by hand, and let go of: the desktop writes down where it is
    void            windowThrown(const Vector2D& speed); // px/s: who holds it knows how fast it was, and lets go next

    void            slide(PHLWINDOW window, const Vector2D& speed);
    void            stopSlide(PHLWINDOW window);
    void            tickSlides();
    void            stopSlides();

    // What Hyprland's own animation `name` is for a window of this size.
    SP<Hyprutils::Animation::SAnimationPropertyConfig> springFor(const std::string& name, const Vector2D& size);
    void                                               makeSprings();
}
