// The Command key. Apps on Linux listen to Control; on a Mac keyboard the same shortcuts belong to
// Command. This sits between the keyboard and the focused app and tells the app what it understands:
// Command+C arrives as Control+C (in a terminal as Control+Shift+C), Command+Left as Home.
// What becomes what is in keys.conf. Nothing in here knows Hyprland, so it is tested on its own.
#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace Dynos {
    enum eModifier : uint8_t {
        MOD_SHIFT = 1,
        MOD_CTRL  = 2,
        MOD_ALT   = 4,
        MOD_SUPER = 8,
    };

    struct SChord {
        uint8_t  mods = 0;
        uint32_t key  = 0; // evdev code; 0: only the modifiers

        bool     operator==(const SChord&) const = default;
    };

    // "super+shift+left". Empty when a word in it is not known.
    std::optional<SChord> parseChord(std::string_view text);

    class CKeyMap {
      public:
        // Adds the lines of a file. A later line wins. Gives what is wrong with it, one problem a line.
        std::string           add(const std::string& text);
        void                  clear();

        // What Command is for this app. An app called "mac:…" gets every key as it is.
        uint8_t               command(const std::string& app) const;
        // What to send instead, one chord after the other. Null: only Command changes.
        const std::vector<SChord>* rule(const std::string& app, const SChord& chord) const;

      private:
        struct SRule {
            std::vector<std::string> apps;
            SChord                   from;
            std::vector<SChord>      to;
        };
        struct SCommand {
            std::vector<std::string> apps;
            uint8_t                  mods = MOD_CTRL;
        };

        std::vector<SRule>    m_rules;
        std::vector<SCommand> m_commands;
        std::map<std::string, std::vector<std::string>> m_groups;
    };

    // Follows the keys that are down and tells one app at a time.
    class CKeyTranslator {
      public:
        struct SOutput {
            std::function<void(uint32_t key, bool down)> key;
            std::function<void(uint8_t mods)>            mods;
            std::function<void()>                        option; // Option, pressed and let go of on its own
        };

        CKeyTranslator(const CKeyMap& map, SOutput out);

        // Another app has the keyboard. Returns the keys it is told are down.
        std::vector<uint32_t> enter(const std::string& app, const std::vector<uint32_t>& down);
        void                  leave();
        void                  key(uint32_t key, bool down);
        // Presses and releases a chord as if it was typed.
        void                  press(const SChord& chord);
        // As long as this is on Command stays Command (a shortcut is being recorded).
        void                  plain(bool on);
        // Something else happened while Option was down: a click, or a shortcut that the app does not get.
        void                  used();
        // What the app knows of the modifiers.
        uint8_t               told() const;

      private:
        static uint8_t        modifierOf(uint32_t key);
        uint8_t               held() const;
        uint8_t               wanted(uint8_t held) const;
        uint32_t              codeFor(uint8_t modifier) const;
        void                  tell(uint8_t mods);
        void                  send(const std::vector<SChord>& chords, uint32_t physical);

        const CKeyMap&              m_map;
        SOutput                     m_out;
        std::string                 m_app;
        std::set<uint32_t>          m_down; // modifiers only
        std::map<uint8_t, uint32_t> m_told; // modifier -> the key the app saw
        std::map<uint32_t, SChord>  m_sent; // key on the keyboard -> what the app got for it
        std::set<uint32_t>          m_ruled; // the ones of these that a rule changed
        bool                        m_plain = false;
        uint32_t                    m_alone = 0; // the Option key that is down, with nothing pressed since
    };
}
