// What dynOS adds to Hyprland: Command as on a Mac, windows that go into the Dock, glass in the shape of
// a panel, and title bars. `hyprctl dynos` is how the desktop talks to it.
#pragma once

#include "../desktop/DesktopTypes.hpp"
#include "../helpers/Color.hpp"
#include "../helpers/math/Math.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

class CWLSurfaceResource;
struct wl_global;

namespace Dynos {
    void                  start();
    void                  stop();

    // Between Hyprland and the app with the keyboard (SeatManager.cpp).
    std::vector<uint32_t> keyboardEnters(SP<CWLSurfaceResource> surface, const std::vector<uint32_t>& down);
    void                  keyboardLeaves();
    void                  key(uint32_t timeMs, uint32_t key, bool down);
    uint32_t              modifiers(uint32_t depressed); // in the bits of xkb

    // What an X11 app reads first (XWM.cpp): the dots per inch of the sharpest screen, and a pointer of the same size on it.
    std::string           resources();
    float                 pointerScale(SP<CWLSurfaceResource> pointer); // (PointerManager.cpp)
    // The title of a window, with the name that the app has in dynOS (Names.hpp).
    std::string           titled(const std::string& app, const std::string& title);

    // Into the Dock and back. Without `dock`: where the Dock said, or the bottom of the screen.
    void                  minimize(PHLWINDOW window, std::optional<CBox> dock = std::nullopt);
    void                  restore(PHLWINDOW window, std::optional<CBox> dock = std::nullopt);
    bool                  minimized(PHLWINDOW window);

    // Is there a wallpaper that goes with the desktops? Then all of the screen changes with them, not only the windows (Renderer.cpp).
    bool                  wallpaperGoes(PHLMONITOR monitor);

    // What tells us where the menus of an app are: one in a sandbox (Flatpak) may use it as well (ProtocolManager.cpp).
    bool                  forMenus(const wl_global* global);
}

// titlebars.cpp
namespace Titlebars {
    void start();
    void stop();
    double above(PHLWINDOW window);  // how high its bar is; 0: it has none
    double inside(PHLWINDOW window); // the app draws a bar of this height itself and leaves the place of the lights free; 0: it does not
    CHyprColor colourOf(PHLWINDOW window); // of a bar, as it is now
}
