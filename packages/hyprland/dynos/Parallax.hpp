// The wallpaper lies further away than the windows, so it moves less when the desktops change, and in the same frame: its
// place follows from where the desktop is, not from an event about it. It takes a picture that is larger than the screen.
// Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <algorithm>
#include <cmath>

namespace Dynos {
    class CParallax {
      public:
        static constexpr double HALF = 2; // desktops from the first one to the middle of the way

        // Which part of its way it has gone at desktop `at`: 0 at the first, always further, never 1. Every step is smaller
        // than the one before, so the first ones can be seen and there is no last one.
        static double place(double at) {
            const double GONE = std::max(at - 1, 0.0);
            return GONE / (GONE + HALF);
        }

        // `gone`: how far desktop `id` is from its place now, in screens, over 0 to the right.
        double shown(long id, double gone) {
            const double AT = place(id - gone), FAR = std::abs(gone);
            if (id != m_id) {
                // Two desktops side by side are one way. After a leap the picture starts where it is and arrives with the windows.
                m_leap = m_id ? m_shown - AT : 0;
                m_from = FAR;
                m_left = 1;
                m_id   = id;
            }
            m_left  = m_from > 1e-6 ? std::min(m_left, FAR / m_from) : 0;
            m_shown = std::clamp(AT + m_leap * m_left, 0.0, 1.0);
            return m_shown;
        }

        double shown() const {
            return m_shown;
        }

      private:
        long   m_id    = 0;
        double m_shown = 0, m_leap = 0, m_from = 0, m_left = 0;
    };
}
