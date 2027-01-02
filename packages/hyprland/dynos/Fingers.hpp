// Three fingers on the trackpad are a hand that holds: they press the left button where the pointer is, move it, and let go.
// So they drag files, select text and move sliders in every app; with Command they move the window below the pointer, with
// Option too they resize it (the shortcuts for the mouse in hyprland.lua do that).
//
// libinput can do this as well (drag_3fg), but it holds the button for 0.7 s after the fingers have left, so nothing can be
// thrown, and it takes a quick movement for a swipe. Here the fingers of a slow movement may be lifted and put down again for
// GRACE, as on a Mac; after a throw the window is free at once. All times are those of the trackpad, not of the moment in which
// they are read: when the computer is busy a whole movement may arrive at once, and it is still the same movement.
// Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <cmath>
#include <deque>
#include <functional>

namespace Dynos {
    class CFingers {
      public:
        static constexpr double SETTLE  = 0.05; // s in which a fourth finger may still land: until then nothing is pressed
        static constexpr double QUICK   = 1500; // px/s: fingers that set out like this may be three of four that swipe, whose last one is late,
        static constexpr double LATE    = 0.10; // s and so it is given this long. The way until then is made up for, as always
        static constexpr double GRACE   = 0.35; // s in which the fingers may come back
        static constexpr double WATCHED = 0.06; // s of the movement that say how fast they were
        static constexpr double RESTED  = 0.05; // s without a movement before they left: they had stopped
        static constexpr double THROWN  = 450;  // px/s, as in Throw.cpp

        struct SHand {
            std::function<void()>                   press, release;
            std::function<void(double x, double y)> move;
            std::function<void(double seconds)>     wait;   // call waited() then; 0: do not
            std::function<bool()>                   window; // is it a window that is being moved?
            std::function<void(double x, double y)> thrown; // px/s: it is let go of at this speed
        };

        explicit CFingers(SHand hand) : m_hand(std::move(hand)) {}

        // How many fingers hold: 3, 4, or 0 for never.
        void hold(int fingers) {
            m_count = fingers;
            if (!fingers)
                drop();
        }

        // These are true when the movement is ours, and nobody else should get it.
        bool begin(int fingers, double now) {
            if (!m_count || fingers != m_count) {
                drop(); // another gesture has begun
                return false;
            }
            m_ours  = true;
            m_begun = now;
            m_way   = {};
            m_path.clear();
            m_path.push_back({0, 0, now});
            if (m_down)
                m_hand.wait(0); // they are back
            return true;
        }
        bool update(double x, double y, double now) {
            if (!m_ours)
                return false;
            m_path.push_back({x, y, now});
            while (m_path.size() > 1 && now - m_path.front().time > WATCHED)
                m_path.pop_front();
            m_way = {m_way.x + x, m_way.y + y, now};
            if (!m_dropped && (m_down || settled(now)))
                go();
            return true;
        }
        // `another`: they did not leave, their number has changed.
        bool end(double now, bool another = false) {
            if (!m_ours)
                return false;
            if (!m_down && !m_dropped && !another && (m_way.x != 0 || m_way.y != 0))
                go(); // a flick that was over before it had settled
            m_ours = m_dropped = false;
            if (!m_down)
                return true;
            if (const auto SPEED = speed(now); !another && std::hypot(SPEED.x, SPEED.y) >= THROWN && m_hand.window()) {
                m_hand.thrown(SPEED.x, SPEED.y);
                drop();
            } else
                m_hand.wait(GRACE);
            return true;
        }
        void waited() {
            if (!m_ours)
                drop();
        }
        // Something else happens on the trackpad or a mouse: a click, scrolling, the pointer moves.
        void other() {
            if (!m_ours)
                drop();
        }
        // Lets go, whatever the fingers do.
        void drop() {
            m_dropped = m_ours;
            if (!m_down)
                return;
            m_down = false;
            m_hand.wait(0);
            m_hand.release();
        }
        bool down() const {
            return m_down;
        }

      private:
        struct SStep {
            double x = 0, y = 0, time = 0;
        };

        bool settled(double now) const {
            const double TIME = now - m_begun;
            return TIME >= LATE || (TIME >= SETTLE && std::hypot(m_way.x, m_way.y) < QUICK * TIME);
        }

        // Presses where the pointer is, and then makes up for the way since the fingers landed.
        void go() {
            if (!m_down) {
                m_down = true;
                m_hand.press();
            }
            m_hand.move(m_way.x, m_way.y);
            m_way = {};
        }

        // Way over time in the last moments. The first step only says when they began.
        SStep speed(double now) const {
            if (m_path.size() < 3 || now - m_path.back().time > RESTED)
                return {};
            double x = 0, y = 0;
            for (size_t i = 1; i < m_path.size(); ++i) {
                x += m_path[i].x;
                y += m_path[i].y;
            }
            const double TIME = std::max(m_path.back().time - m_path.front().time, 1e-3);
            return {x / TIME, y / TIME};
        }

        SHand             m_hand;
        int               m_count = 0;
        bool              m_ours = false, m_down = false, m_dropped = false;
        double            m_begun = 0;
        SStep             m_way;
        std::deque<SStep> m_path;
    };
}
