// Where a window opens and how large (PlacesLaw.hpp). What closed is noted in ~/.local/state/dynos/places.
#pragma once

#include "../desktop/DesktopTypes.hpp"
#include "../helpers/math/Math.hpp"

#include <optional>

namespace Dynos {
    // From DefaultFloatingAlgorithm::newTarget, for a window that is seen for the first time. `asked`: where Hyprland would put it, as large
    // as the app asked. Nothing for one that somebody else places: a rule, an X11 app that knows where, the window it belongs to.
    std::optional<CBox> opensAt(PHLWINDOW window, const CBox& asked, const CBox& free);

    // Who gets the keyboard when this window goes away: the one used last on that desktop (ConfigActions.cpp).
    PHLWINDOW           usedBefore(PHLWORKSPACE desktop, PHLWINDOW gone);

    void                startPlaces();
    void                stopPlaces();
}
