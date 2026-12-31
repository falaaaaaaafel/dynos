// The law of a swipe from one desktop to the next. The desktops are things that the fingers hold:
// - they follow the fingers, back past the beginning too, and a swipe that starts while they still move takes them where they are;
// - when the fingers leave they go on at the speed of the fingers, and that speed says where: to the desktop that they would
//   coast to. So a short flick is enough, a slow movement has to come past the middle (or what was chosen), and one that turned back goes back;
// - where there is no desktop they give way less and less, and come back.
// `way` is that of the fingers, in units of the trackpad: over 0 is to the right one. `far` is the way of a whole desktop.
// All times are those of the trackpad, in s, as in Fingers.hpp. Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <algorithm>
#include <cmath>
#include <deque>

namespace Dynos {
    class CSpaces {
      public:
        static constexpr double WATCHED = 0.06; // s of the movement that say how fast the fingers were
        static constexpr double RESTED  = 0.05; // s without a movement before they left: they had stopped
        static constexpr double COASTS  = 0.25; // s: at speed v they would come v·COASTS further
        static constexpr double GIVES   = 0.55; // of the way of the fingers, at the first moment past the last desktop
        static constexpr double OMEGA   = 22;   // 1/s, of the spring `spaces` (hyprland.lua, shell.qml) at tempo 1. It does not swing over (ζ = 1)

        void begin() {
            m_path.clear();
        }
        void moved(double way, double now) {
            m_path.push_back({way, now});
            while (m_path.size() > 2 && now - m_path.front().time > WATCHED)
                m_path.pop_front();
        }
        // Units per s when the fingers left.
        double speed(double now) const {
            if (m_path.size() < 2 || now - m_path.back().time > RESTED)
                return 0;
            return (m_path.back().way - m_path.front().way) / std::max(m_path.back().time - m_path.front().time, 1e-3);
        }

        // -1: to the left one, 1: to the right one, 0: back. `part`: how much of the way it takes (Constants, Trackpad).
        static int lands(double way, double speed, double far, double part = 0.5) {
            const double END = way + speed * COASTS;
            return END * way <= 0 || std::abs(END) < far * part ? 0 : way < 0 ? -1 : 1;
        }

        // How much of a desktop shows past the last one, for `over` desktops of the fingers: GIVES·over at first, never 1.
        static double band(double over) {
            return 1 - 1 / (std::max(over, 0.0) * GIVES + 1);
        }

        static double omega(double tempo) {
            return OMEGA * tempo;
        }

        // The spring counts from 0, where it begins, to 1, its goal. It starts at the `speed` of the fingers (px/s) with `left` px
        // to go. x = (v/ω − 1 …)e^−ωt passes the goal only when v > ω, so that is the most.
        static double start(double speed, double left, double omega) {
            return std::abs(left) < 1 ? 0 : std::clamp(speed / left, -omega, omega);
        }

      private:
        struct SStep {
            double way = 0, time = 0;
        };
        std::deque<SStep> m_path;
    };
}
