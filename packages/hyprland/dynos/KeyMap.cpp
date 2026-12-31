#include "KeyMap.hpp"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <sstream>

#include <fnmatch.h>

using namespace Dynos;

static constexpr std::array<uint8_t, 4> MODIFIERS = {MOD_CTRL, MOD_SHIFT, MOD_ALT, MOD_SUPER};

static const std::map<std::string, uint32_t, std::less<>>& keyNames() {
    static const std::map<std::string, uint32_t, std::less<>> NAMES = [] {
        std::map<std::string, uint32_t, std::less<>> names = {
            {"left", KEY_LEFT},         {"right", KEY_RIGHT},         {"up", KEY_UP},           {"down", KEY_DOWN},           {"home", KEY_HOME},
            {"end", KEY_END},           {"pageup", KEY_PAGEUP},       {"pagedown", KEY_PAGEDOWN}, {"backspace", KEY_BACKSPACE}, {"delete", KEY_DELETE},
            {"return", KEY_ENTER},      {"enter", KEY_ENTER},         {"tab", KEY_TAB},         {"space", KEY_SPACE},         {"escape", KEY_ESC},
            {"comma", KEY_COMMA},       {"period", KEY_DOT},          {"slash", KEY_SLASH},     {"backslash", KEY_BACKSLASH}, {"semicolon", KEY_SEMICOLON},
            {"apostrophe", KEY_APOSTROPHE}, {"bracketleft", KEY_LEFTBRACE}, {"bracketright", KEY_RIGHTBRACE}, {"minus", KEY_MINUS}, {"equal", KEY_EQUAL},
            {"grave", KEY_GRAVE},       {"insert", KEY_INSERT},       {"print", KEY_SYSRQ},     {"menu", KEY_COMPOSE},
        };
        constexpr std::array<std::pair<std::string_view, uint32_t>, 4> ROWS = {{{"1234567890", KEY_1}, {"qwertyuiop", KEY_Q}, {"asdfghjkl", KEY_A}, {"zxcvbnm", KEY_Z}}};
        for (const auto& [letters, first] : ROWS) {
            for (size_t i = 0; i < letters.size(); ++i)
                names.emplace(std::string(1, letters[i]), first + i);
        }
        for (uint32_t i = 1; i <= 12; ++i)
            names.emplace("f" + std::to_string(i), i <= 10 ? KEY_F1 + i - 1 : KEY_F11 + i - 11);
        return names;
    }();
    return NAMES;
}

static std::vector<std::string> words(const std::string& text) {
    std::istringstream       in(text);
    std::vector<std::string> out;
    for (std::string word; in >> word;)
        out.push_back(word);
    return out;
}

static bool fits(const std::vector<std::string>& patterns, const std::string& app) {
    return std::ranges::any_of(patterns, [&](const auto& pattern) { return fnmatch(pattern.c_str(), app.c_str(), FNM_CASEFOLD) == 0; });
}

std::optional<SChord> Dynos::parseChord(std::string_view text) {
    SChord chord;
    while (!text.empty()) {
        const auto  PLUS = text.find('+');
        std::string word{text.substr(0, PLUS)};
        text = PLUS == std::string_view::npos ? std::string_view{} : text.substr(PLUS + 1);
        std::ranges::transform(word, word.begin(), [](unsigned char c) { return std::tolower(c); });

        if (word == "super" || word == "command" || word == "cmd")
            chord.mods |= MOD_SUPER;
        else if (word == "ctrl" || word == "control")
            chord.mods |= MOD_CTRL;
        else if (word == "alt" || word == "option")
            chord.mods |= MOD_ALT;
        else if (word == "shift")
            chord.mods |= MOD_SHIFT;
        else if (const auto KEY = keyNames().find(word); KEY != keyNames().end() && !chord.key)
            chord.key = KEY->second;
        else
            return std::nullopt;
    }
    return chord.mods || chord.key ? std::optional{chord} : std::nullopt;
}

// ---- the file ---------------------------------------------------------------
//   command [APP…] = ctrl            what Command is; no app means every app
//   [APP…:] CHORD = CHORD[, CHORD…]  one shortcut
//   group NAME = APP…                a name for all of them, in the lines below it
std::string CKeyMap::add(const std::string& text) {
    std::istringstream in(text);
    std::string        problems;
    int                number = 0;
    for (std::string line; std::getline(in, line);) {
        ++number;
        if (const auto HASH = line.find('#'); HASH != std::string::npos)
            line.erase(HASH);
        if (words(line).empty())
            continue;

        const auto WRONG = [&](const std::string& why) { problems += "line " + std::to_string(number) + ": " + why + "\n"; };
        const auto EQUALS = line.find('=');
        if (EQUALS == std::string::npos) {
            WRONG("no =");
            continue;
        }
        std::string left = line.substr(0, EQUALS), right = line.substr(EQUALS + 1);
        const auto  apps = [&](const std::vector<std::string>& named) {
            std::vector<std::string> all;
            for (const auto& name : named) {
                const auto GROUP = m_groups.find(name);
                if (GROUP == m_groups.end())
                    all.push_back(name);
                else
                    all.insert(all.end(), GROUP->second.begin(), GROUP->second.end());
            }
            return all;
        };

        auto        first = words(left);
        if (!first.empty() && first.front() == "group") {
            if (first.size() != 2 || words(right).empty())
                WRONG("a group is one name and its apps");
            else
                m_groups[first.back()] = apps(words(right));
            continue;
        }
        if (!first.empty() && first.front() == "command") {
            first.erase(first.begin());
            const auto TO = words(right);
            const auto CHORD = TO.size() == 1 ? parseChord(TO.front()) : std::nullopt;
            if (!CHORD || CHORD->key)
                WRONG("Command can only be modifiers");
            else
                m_commands.push_back({.apps = first.empty() ? std::vector<std::string>{"*"} : apps(first), .mods = CHORD->mods});
            continue;
        }

        SRule rule;
        if (const auto COLON = left.find(':'); COLON != std::string::npos) {
            rule.apps = apps(words(left.substr(0, COLON)));
            left.erase(0, COLON + 1);
        }
        if (rule.apps.empty())
            rule.apps = {"*"};
        const auto FROM = words(left);
        const auto CHORD = FROM.size() == 1 ? parseChord(FROM.front()) : std::nullopt;
        if (!CHORD || !CHORD->key) {
            WRONG("not a shortcut: " + left);
            continue;
        }
        rule.from = *CHORD;
        std::ranges::replace(right, ',', ' ');
        bool good = true;
        for (const auto& word : words(right)) {
            const auto TO = parseChord(word);
            good          = good && TO && TO->key;
            if (good)
                rule.to.push_back(*TO);
        }
        if (!good || rule.to.empty())
            WRONG("not a shortcut: " + right);
        else
            m_rules.push_back(std::move(rule));
    }
    return problems;
}

void CKeyMap::clear() {
    m_rules.clear();
    m_commands.clear();
    m_groups.clear();
}

// A Mac app has a Command key of its own, and knows what it does in text.
static bool knowsCommand(const std::string& app) {
    return app.starts_with("mac:");
}

uint8_t CKeyMap::command(const std::string& app) const {
    if (knowsCommand(app))
        return MOD_SUPER;
    for (auto it = m_commands.rbegin(); it != m_commands.rend(); ++it) {
        if (fits(it->apps, app))
            return it->mods;
    }
    return MOD_SUPER;
}

const std::vector<SChord>* CKeyMap::rule(const std::string& app, const SChord& chord) const {
    if (knowsCommand(app))
        return nullptr;
    for (auto it = m_rules.rbegin(); it != m_rules.rend(); ++it) {
        if (it->from == chord && fits(it->apps, app))
            return &it->to;
    }
    return nullptr;
}

// ---- one app at a time --------------------------------------------------------
CKeyTranslator::CKeyTranslator(const CKeyMap& map, SOutput out) : m_map(map), m_out(std::move(out)) {}

uint8_t CKeyTranslator::modifierOf(uint32_t key) {
    switch (key) {
        case KEY_LEFTSHIFT:
        case KEY_RIGHTSHIFT: return MOD_SHIFT;
        case KEY_LEFTCTRL:
        case KEY_RIGHTCTRL: return MOD_CTRL;
        case KEY_LEFTALT:
        case KEY_RIGHTALT: return MOD_ALT;
        case KEY_LEFTMETA:
        case KEY_RIGHTMETA: return MOD_SUPER;
        default: return 0;
    }
}

uint8_t CKeyTranslator::held() const {
    uint8_t mods = 0;
    for (const auto KEY : m_down)
        mods |= modifierOf(KEY);
    return mods;
}

uint8_t CKeyTranslator::wanted(uint8_t held) const {
    if (m_plain || !(held & MOD_SUPER))
        return held;
    return (held & ~MOD_SUPER) | m_map.command(m_app);
}

uint8_t CKeyTranslator::told() const {
    uint8_t mods = 0;
    for (const auto& [modifier, key] : m_told)
        mods |= modifier;
    return mods;
}

// The key the person holds for it, or the left one when it stands in for another.
uint32_t CKeyTranslator::codeFor(uint8_t modifier) const {
    for (const auto KEY : m_down) {
        if (modifierOf(KEY) == modifier)
            return KEY;
    }
    switch (modifier) {
        case MOD_SHIFT: return KEY_LEFTSHIFT;
        case MOD_CTRL: return KEY_LEFTCTRL;
        case MOD_ALT: return KEY_LEFTALT;
        default: return KEY_LEFTMETA;
    }
}

// Presses first and releases after: an app opens its menu bar when Alt goes down and up with nothing in between.
void CKeyTranslator::tell(uint8_t mods) {
    if (told() == mods)
        return;
    for (const auto MODIFIER : MODIFIERS) {
        if ((mods & MODIFIER) && !m_told.contains(MODIFIER)) {
            m_told[MODIFIER] = codeFor(MODIFIER);
            m_out.key(m_told[MODIFIER], true);
        }
    }
    for (const auto MODIFIER : MODIFIERS) {
        if (const auto IT = m_told.find(MODIFIER); !(mods & MODIFIER) && IT != m_told.end()) {
            m_out.key(IT->second, false);
            m_told.erase(IT);
        }
    }
    m_out.mods(mods);
}

std::vector<uint32_t> CKeyTranslator::enter(const std::string& app, const std::vector<uint32_t>& down) {
    leave();
    m_app = app;
    std::vector<uint32_t> keys;
    for (const auto KEY : down) {
        if (modifierOf(KEY))
            m_down.insert(KEY);
        else
            keys.push_back(KEY);
    }
    for (const auto MODIFIER : MODIFIERS) {
        if (wanted(held()) & MODIFIER) {
            m_told[MODIFIER] = codeFor(MODIFIER);
            keys.push_back(m_told[MODIFIER]);
        }
    }
    return keys;
}

void CKeyTranslator::leave() {
    m_down.clear();
    m_told.clear();
    m_sent.clear();
    m_ruled.clear();
    m_alone = 0;
}

void CKeyTranslator::used() {
    m_alone = 0;
}

void CKeyTranslator::plain(bool on) {
    m_plain = on;
}

void CKeyTranslator::send(const std::vector<SChord>& chords, uint32_t physical) {
    for (size_t i = 0; i < chords.size(); ++i) {
        tell(chords[i].mods);
        m_out.key(chords[i].key, true);
        if (i + 1 < chords.size() || !physical)
            m_out.key(chords[i].key, false);
        else {
            m_sent[physical] = chords[i];
            m_ruled.insert(physical);
        }
    }
}

void CKeyTranslator::press(const SChord& chord) {
    const auto* RULE = m_map.rule(m_app, chord);
    send(RULE ? *RULE : std::vector<SChord>{{.mods = wanted(chord.mods), .key = chord.key}}, 0);
    tell(wanted(held()));
}

void CKeyTranslator::key(uint32_t key, bool down) {
    if (modifierOf(key)) {
        const bool OPTION = !down && m_alone == key;
        m_alone           = down && m_down.empty() && modifierOf(key) == MOD_ALT && !m_plain ? key : 0;
        if (down)
            m_down.insert(key);
        else
            m_down.erase(key);
        // The menus are in the island. With another key in between the app does not open a menu bar of its own.
        if (OPTION && m_out.option) {
            tell(told() | MOD_CTRL);
            tell(0);
            m_out.option();
            return;
        }
        // While a changed shortcut is held the app keeps what that shortcut needs, except what is let go of.
        const auto WANTED = wanted(held());
        tell(m_ruled.empty() ? WANTED : told() & (down ? told() : WANTED));
        return;
    }

    used();
    if (down) {
        const SChord CHORD = {.mods = held(), .key = key};
        if (const auto* RULE = m_plain || !CHORD.mods ? nullptr : m_map.rule(m_app, CHORD); RULE) {
            send(*RULE, key);
            return;
        }
        tell(wanted(CHORD.mods));
        m_sent[key] = {.mods = 0, .key = key};
        m_out.key(key, true);
        return;
    }

    const auto SENT = m_sent.find(key);
    m_out.key(SENT == m_sent.end() ? key : SENT->second.key, false);
    if (SENT != m_sent.end())
        m_sent.erase(SENT);
    // Back to what is held, for a click that follows. Alt waits for the next key: pressed again and let go of
    // with nothing in between it would open the menu bar.
    if (m_ruled.erase(key) && m_ruled.empty()) {
        const auto WANTED = wanted(held());
        tell(WANTED & MOD_ALT && !(told() & MOD_ALT) ? WANTED & ~MOD_ALT : WANTED);
    }
}
