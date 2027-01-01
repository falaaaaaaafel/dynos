// The menus, lists and hints of all apps (xdg popups) open like those of the desktop: they fade in on the last part of their way out of the pointer, and go back so.
// The app draws its menu as always. What is seen of it, how large and how strong, is decided here for each frame, and below it is a pane
// of glass that has exactly the shape of that moment. The law is in Morph.hpp.
#pragma once

#include "Morph.hpp"

#include "../helpers/math/Math.hpp"
#include "../helpers/memory/Memory.hpp"

#include <hyprutils/animation/AnimationConfig.hpp>

#include <optional>
#include <string>

class CWLSurfaceResource;

namespace Dynos {
    // One moment of it. All of it in logical pixels, as seen from where its menu was said to be.
    struct SMorphed {
        CBox        full;  // the menu when it is open
        CBox        shape; // the glass
        double      radius = 0, power = 2;
        CBox        clip; // no more of the menu than this is seen: the shape, and at last what the app draws around its menu, a shadow
        double      clipRadius = 0;
        double      part       = 1; // how large what lies on the glass is
        float       ink        = 1; // and how strong
        float       glass      = 1; // how strong the glass is; 0: another surface of the same menu, which has none of its own
        std::string paneOf;         // whose look it has

        CBox        laid(const CBox& box) const; // where a part of the menu is now
        static CBox pixels(const CBox& box, double scale); // whole ones, so that no edge ever goes back a pixel on its way
    };

    // The way of one menu, there or back.
    class CMorph {
      public:
        // `at`: where the surface of the menu is, `pointer`: where the pointer is. `ofMenu`: it is a submenu. Nothing: it does not move, or moves by itself.
        static std::optional<CMorph>                        born(SP<CWLSurfaceResource> surface, const Vector2D& at, const Vector2D& pointer, bool ofMenu, const std::string& paneOf, bool glassStays);
        CMorph                                              back(double t) const; // from where it is, to the point it came from

        void                                                measure(SP<CWLSurfaceResource> surface); // a menu may change on its way
        SMorphed                                            at(double t, const Vector2D& surface) const; // t: 0 to 1, evenly, in the time that pace() says
        SP<Hyprutils::Animation::SAnimationPropertyConfig>  pace() const;

      private:
        Morph::SWay                                         m_way;
        double                                              m_lasts = 0;
        SP<Hyprutils::Animation::SAnimationPropertyConfig>  m_pace;
        CBox                                                m_full; // seen from the corner of its surface
        double                                              m_corner = 0, m_around = 0;
        Vector2D                                            m_from; // seen from the corner of m_full
        std::string                                         m_paneOf;
        bool                                                m_glassStays = false;
    };
}
