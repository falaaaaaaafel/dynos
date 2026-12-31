// The wallpaper lies further away than the windows, so it moves less when the desktops change, and in the same frame: its
// place follows from where the desktop is, not from an event about it. It takes a picture that is larger than the screen.
// Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <algorithm>
#include <cmath>

namespace Dynos {
    class CParallax {
      public:
        static constexpr int    NEAR = 3;    // ways between desktops, from the first on, that are all as long as each other
        static constexpr double WAY  = 0.25; // each of them, as a part of what the picture is larger than the screen

        // Where it lies at desktop `id`, 0 to 1. The first ones lie at the same distance, and after them there is always some way left.
        // `dots`: how many dots of the screen the whole way is. It rests on a whole one, and is as sharp there as it was painted.
        static double stop(long id, double dots = 0) {
            const double GONE = std::max(id - 1L, 0L), AT = GONE <= NEAR ? GONE * WAY : 1 - (1 - NEAR * WAY) / (GONE - NEAR + 1);
            return dots >= 1 ? std::round(AT * dots) / dots : AT;
        }

        // Between two desktops it goes straight on. The windows and the picture then keep one proportion through the whole
        // movement, as things do that lie one behind the other; a curve in here looks as if the picture slipped below them.
        static double place(double at, double dots = 0) {
            const double LEFT = std::floor(at), PART = at - LEFT;
            return std::lerp(stop(std::lround(LEFT), dots), stop(std::lround(LEFT) + 1, dots), PART);
        }

        // On its way it lies between the dots. It goes a dot or two in a frame, and less at the end: from one whole dot to another that
        // would be one, none, one, two, and looks as if it got stuck again and again. `left`: how far it is out of its place, in dots.
        // The picture is laid on `whole` ones, so that it never gets wider or narrower, and what is missing is `part` of one: so much
        // further is it looked at.
        struct SDots {
            double whole = 0, part = 0;
        };
        static SDots laid(double left) {
            const double WHOLE = std::floor(left + 1e-4), PART = left - WHOLE;
            return {WHOLE, PART < 1e-3 ? 0 : PART};
        }

        // `gone`: how far desktop `id` is from its place now, in screens, over 0 to the right.
        double shown(long id, double gone, double dots = 0) {
            const double WHERE = id - gone, AT = place(WHERE, dots), FAR = std::abs(gone);
            if (id != m_id) {
                // Two desktops side by side are one way. After a leap the picture starts where it is and arrives with the windows.
                // When the fingers let go in between, that is no leap: the way goes on from where it is.
                m_leap = m_id && std::abs(WHERE - m_where) > FRAME ? m_shown - AT : 0;
                m_from = FAR;
                m_left = 1;
                m_id   = id;
            }
            m_left  = m_from > 1e-6 ? std::min(m_left, FAR / m_from) : 0;
            m_where = WHERE;
            m_shown = std::clamp(AT + m_leap * m_left, 0.0, 1.0);
            return m_shown;
        }

        double shown() const {
            return m_shown;
        }

      private:
        static constexpr double FRAME = 0.1; // desktops that a fast swipe goes from one frame to the next

        long   m_id    = 0;
        double m_where = 0, m_shown = 0, m_leap = 0, m_from = 0, m_left = 0;
    };
}
