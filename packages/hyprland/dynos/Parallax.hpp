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
        static double stop(long id) {
            const double GONE = std::max(id - 1L, 0L);
            return GONE <= NEAR ? GONE * WAY : 1 - (1 - NEAR * WAY) / (GONE - NEAR + 1);
        }

        // Between two desktops it goes straight on. The windows and the picture then keep one proportion through the whole
        // movement, as things do that lie one behind the other; a curve in here looks as if the picture slipped below them.
        static double place(double at) {
            const double LEFT = std::floor(at), PART = at - LEFT;
            return std::lerp(stop(std::lround(LEFT)), stop(std::lround(LEFT) + 1), PART);
        }

        // `gone`: how far desktop `id` is from its place now, in screens, over 0 to the right.
        double shown(long id, double gone) {
            const double WHERE = id - gone, AT = place(WHERE), FAR = std::abs(gone);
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
