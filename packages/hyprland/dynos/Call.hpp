// Fn and Command together call Dynio, the assistant. Held, one talks for as long as they are down; tapped, Dynio listens
// until it is quiet. With any other key they are an ordinary shortcut (Fn Command Left is Command Home).
#pragma once

#include <cstdint>
#include <vector>

namespace Dynos {
    class CCall {
      public:
        enum eWord : uint8_t {
            CALL_DOWN,
            CALL_UP,
            CALL_CANCEL,
        };
        static constexpr int WAIT = 120; // ms until it is clear that no other key follows

        // `waits` becomes true when wait() has to be called WAIT later.
        std::vector<eWord> key(uint32_t code, bool down, bool& waits) {
            waits = false;
            const bool FN = code == 464, COMMAND = code == 125 || code == 126;
            if (!FN && !COMMAND) {
                const auto BEFORE = m_state;
                if (down && (m_fn || m_command))
                    m_state = SPOILT;
                return BEFORE == TALKING && m_state == SPOILT ? std::vector{CALL_CANCEL} : std::vector<eWord>{};
            }
            (FN ? m_fn : m_command) = down;
            if (down) {
                if (m_state == IDLE && m_fn && m_command) {
                    m_state = WAITING;
                    waits   = true;
                }
                return {};
            }
            const auto BEFORE = m_state;
            m_state           = m_fn || m_command ? (BEFORE == IDLE ? IDLE : SPOILT) : IDLE;
            return BEFORE == WAITING ? std::vector{CALL_DOWN, CALL_UP} : BEFORE == TALKING ? std::vector{CALL_UP} : std::vector<eWord>{};
        }

        std::vector<eWord> wait() {
            if (m_state != WAITING)
                return {};
            m_state = TALKING;
            return {CALL_DOWN};
        }

      private:
        enum eState : uint8_t { IDLE, WAITING, TALKING, SPOILT } m_state = IDLE;
        bool m_fn = false, m_command = false;
    };
}
