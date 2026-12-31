// The room around what an app draws. A round corner takes away what an app has put there: a letter, half a button. So the app
// gets the largest box that lies whole inside its window. What its edge stands on goes on outward from there to where the window
// ends, and what the edge cuts dissolves on the way (surface.frag). So this room looks like a part of the app and not like a frame,
// and a click in it reaches what lies nearest.
#pragma once

#include "../desktop/DesktopTypes.hpp"
#include "../helpers/math/Math.hpp"

#include <optional>

class CWLSurfaceResource;

namespace Dynos {
    using Room = Hyprutils::Math::SBoxExtents;

    Room     roomOf(PHLWINDOW window);
    CBox     bodyOf(PHLWINDOW window);                             // what the app draws and its room, as it is now
    CBox     wholeOf(PHLWINDOW window);                            // the same with a bar above: where a person sees the window end
    Vector2D intoApp(PHLWINDOW window, const Vector2D& at);        // from the room to the nearest place of the app
    CRegion  withRoom(SP<CWLSurfaceResource> surface, CRegion damage); // an edge that changes, changes the room beside it

    // A menu, a list or a hint of an old app (X11) is a window of its own, but nobody would call it one: it gets no glass, no
    // room and no lights. How round it is: like every other menu if it fills its box, and as it is if it draws its own shape.
    std::optional<double> menuOf(const Desktop::View::CWindow& window);

    // An X11 app resizes its window itself. One that wants more than there is, as a Windows app that fills "the screen", gets
    // what the island and the Dock leave free (Window.cpp).
    void     grew(PHLWINDOW window);
    // A film out of a page that stays in sight over everything else (hyprland.lua gives it the tag). It is only a picture: no
    // bar, no room, and its corners are cut like those of a photo.
    bool     picture(PHLWINDOW window);

    void     startRoom();
    void     stopRoom();
}
