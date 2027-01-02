// What kinds of shaders a screen needs: one for a window with round corners, another for one that is solid, and so on. Hyprland makes each
// of them when the first window of its kind is drawn, and everything stands still for as long as that takes: 50 to 100 ms, in the middle of
// the animation with which that window opens. So they are made before the first picture (Ready.cpp), and what this computer needed in
// its own programs is remembered for the next time.
#pragma once

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <sstream>
#include <string>
#include <vector>

namespace Dynos {
    struct SKind {
        uint32_t shader = 0, features = 0, from = 0, to = 0; // as Hyprland numbers them (ShaderLoader.hpp)
        bool     operator==(const SKind&) const = default;
    };

    class CKinds {
      public:
        static constexpr size_t MOST = 96; // remembered: nobody waits for a list without an end

        // `version`: of Hyprland and its list of shaders. The numbers of another one may mean something else.
        CKinds(std::string version, std::vector<SKind> known) : m_version(std::move(version)), m_known(std::move(known)) {}

        // What was remembered. True: it is of this version.
        bool read(const std::string& text) {
            std::istringstream in(text);
            std::string        line;
            if (!std::getline(in, line) || line != m_version)
                return false;
            SKind kind;
            while (std::getline(in, line)) {
                std::istringstream words(line);
                if (words >> kind.shader >> kind.features >> kind.from >> kind.to && !knows(kind) && m_known.size() < MOST)
                    m_known.push_back(kind);
            }
            return true;
        }

        // A kind was needed that was not ready. The line that remembers it, or nothing.
        std::string met(const SKind& kind) {
            if (knows(kind) || m_known.size() >= MOST)
                return "";
            m_known.push_back(kind);
            return std::to_string(kind.shader) + " " + std::to_string(kind.features) + " " + std::to_string(kind.from) + " " + std::to_string(kind.to) + "\n";
        }

        const std::string& version() const {
            return m_version;
        }
        const std::vector<SKind>& all() const {
            return m_known;
        }

      private:
        bool knows(const SKind& kind) const {
            return std::ranges::find(m_known, kind) != m_known.end();
        }

        std::string        m_version;
        std::vector<SKind> m_known;
    };
}
