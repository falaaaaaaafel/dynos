// Tests src/dynos/KeyMap.cpp: what an app hears for what is typed.
#include "KeyMap.hpp"

#include <linux/input-event-codes.h>

#include <algorithm>
#include <fstream>
#include <iostream>
#include <sstream>

using namespace Dynos;

static int failed = 0;

struct Bench {
    CKeyMap            map;
    std::ostringstream heard;
    CKeyTranslator     keys{map,
                        {.key  = [this](uint32_t key, bool down) { heard << (down ? "+" : "-") << name(key) << " "; },
                         .mods = [this](uint8_t mods) { heard << "[" << (mods & MOD_CTRL ? "C" : "") << (mods & MOD_SHIFT ? "S" : "") << (mods & MOD_ALT ? "A" : "") << (mods & MOD_SUPER ? "W" : "") << "] "; },
                         .option = [this] { heard << "menus "; }}};

    static std::string name(uint32_t key) {
        switch (key) {
            case KEY_LEFTCTRL: return "ctrl";
            case KEY_LEFTSHIFT: return "shift";
            case KEY_LEFTALT: return "alt";
            case KEY_LEFTMETA: return "super";
            case KEY_C: return "c";
            case KEY_HOME: return "home";
            case KEY_LEFT: return "left";
            case KEY_BACKSPACE: return "backspace";
            case KEY_DELETE: return "delete";
            case KEY_U: return "u";
            case KEY_A: return "a";
            default: return std::to_string(key);
        }
    }
    // "+super +c -c -super"
    void check(const std::string& app, const std::string& typed, const std::string& expected) {
        keys.enter(app, {});
        heard.str("");
        std::istringstream in(typed);
        for (std::string word; in >> word;) {
            const auto CHORD = parseChord(word.substr(1));
            uint32_t   key   = CHORD ? CHORD->key : 0;
            if (CHORD && !key)
                key = CHORD->mods == MOD_CTRL ? KEY_LEFTCTRL : CHORD->mods == MOD_SHIFT ? KEY_LEFTSHIFT : CHORD->mods == MOD_ALT ? KEY_LEFTALT : KEY_LEFTMETA;
            keys.key(key, word[0] == '+');
        }
        say(app + ": " + typed, heard.str(), expected + " ");
    }
    static void say(const std::string& what, const std::string& got, const std::string& expected) {
        const bool OK = got == expected;
        failed += !OK;
        std::cout << (OK ? "OK     " : "FAILED ") << what << (OK ? "" : "\n   heard    " + got + "\n   expected " + expected) << "\n";
    }
};

int main(int, char** argv) {
    Bench             b;
    std::stringstream file;
    file << std::ifstream(argv[1]).rdbuf();
    Bench::say("keys.conf has no mistakes", b.map.add(file.str()), "");

    b.check("firefox", "+super +c -c -super", "+ctrl [C] +c -c -ctrl []");
    b.check("kitty", "+super +c -c -super", "+ctrl +shift [CS] +c -c -ctrl -shift []");
    b.check("kitty", "+super +period -period -super", "+ctrl +shift [CS] -shift [C] +c -c +shift [CS] -ctrl -shift []");
    b.check("org.gnome.Ptyxis.Devel", "+super +period -period -super", "+ctrl +shift [CS] -shift [C] +c -c +shift [CS] -ctrl -shift []");
    b.check("firefox", "+super +period -period -super", "+ctrl [C] -ctrl [] +1 -1 +ctrl [C] -ctrl []");
    b.check("org.mozilla.firefox", "+super +y -y -super", "+ctrl [C] +35 -35 -ctrl []");
    b.check("com.vscodium.codium", "+ctrl +a -a -ctrl", "+ctrl [C] +a -a -ctrl []");
    b.check("kitty", "+ctrl +c -c -ctrl", "+ctrl [C] +c -c -ctrl []");
    b.check("qemu-system-x86_64", "+super +c -c -super", "+super [W] +c -c -super []");
    b.check("mac:TextEdit", "+super +c -c -super", "+super [W] +c -c -super []");
    b.check("mac:TextEdit", "+super +left -left -super", "+super [W] +left -left -super []");
    b.check("firefox", "+super +left -left -super", "+ctrl [C] -ctrl [] +home -home +ctrl [C] -ctrl []");
    b.check("firefox", "+super +left -super -left", "+ctrl [C] -ctrl [] +home -home");
    b.check("firefox", "+alt +left -left -alt", "+alt [A] +ctrl -alt [C] +left -left -ctrl []");
    b.check("firefox", "+alt +left -left +c -c -alt", "+alt [A] +ctrl -alt [C] +left -left -ctrl [] +alt [A] +c -c -alt []");
    b.check("firefox", "+super +backspace -backspace -super",
            "+ctrl [C] +shift -ctrl [S] +home -home -shift [] +backspace -backspace +ctrl [C] -ctrl []");
    b.check("org.gnome.Nautilus", "+super +backspace -backspace -super", "+ctrl [C] -ctrl [] +delete -delete +ctrl [C] -ctrl []");
    b.check("kitty", "+super +backspace -backspace -super", "+ctrl +shift [CS] -shift [C] +u -u +shift [CS] -ctrl -shift []");
    b.check("firefox", "+ctrl +a -a -ctrl", "+ctrl [C] -ctrl [] +home -home +ctrl [C] -ctrl []");
    b.check("firefox", "+super +a -a -super", "+ctrl [C] +a -a -ctrl []");
    b.check("kitty", "+ctrl +a -a -ctrl", "+ctrl [C] +a -a -ctrl []");
    b.check("org.dynos.Quantum", "+super +t -t -super", "+super [W] +20 -20 -super []");
    b.check("org.dynos.Quantum", "+ctrl +c -c -ctrl", "+ctrl [C] +c -c -ctrl []");
    b.check("org.dynos.Quantum", "+super +up -up -super", "+super [W] +103 -103 -super []");
    b.check("org.dynos.Vault", "+super +backspace -backspace -super", "+ctrl [C] +backspace -backspace -ctrl []");
    b.check("org.dynos.Vault", "+alt +backspace -backspace -alt", "+alt [A] +backspace -backspace -alt []");
    b.check("layer:dynos-ground", "+super +backspace -backspace -super", "+ctrl [C] +backspace -backspace -ctrl []");
    b.check("firefox", "+c -c", "+c -c");

    // Focus moves while Command is down, as after Command+Tab.
    const auto DOWN = b.keys.enter("firefox", {KEY_LEFTMETA, KEY_C});
    Bench::say("focus with Command held", std::to_string(DOWN.size()) + Bench::name(DOWN[0]) + Bench::name(DOWN[1]) + std::to_string(b.keys.told()), "2cctrl2");
    b.heard.str("");
    b.keys.key(KEY_LEFTMETA, false);
    Bench::say("and let go after", b.heard.str(), "-ctrl [] ");

    b.keys.enter("firefox", {});
    b.heard.str("");
    b.keys.press(*parseChord("super+c"));
    Bench::say("Copy from the menu bar", b.heard.str(), "+ctrl [C] +c -c -ctrl [] ");

    // Option on its own is for the menus in the island, and the app must not take it for its own menu bar.
    b.check("firefox", "+alt -alt", "+alt [A] +ctrl [CA] -ctrl -alt [] menus");
    b.check("firefox", "+alt +f -f -alt", "+alt [A] +33 -33 -alt []");
    b.check("firefox", "+super +alt -alt -super", "+ctrl [C] +alt [CA] -alt [C] -ctrl []");
    b.check("org.dynos.Quantum", "+alt -alt", "+alt [A] +ctrl [CA] -ctrl -alt [] menus");
    b.check("qemu-system-x86_64", "+alt -alt", "+alt [A] +ctrl [CA] -ctrl -alt [] menus");
    b.keys.enter("firefox", {});
    b.heard.str("");
    b.keys.key(KEY_LEFTALT, true);
    b.keys.used();
    b.keys.key(KEY_LEFTALT, false);
    Bench::say("Option and a click", b.heard.str(), "+alt [A] -alt [] ");

    b.keys.plain(true);
    b.check("quickshell", "+super +c -c -super", "+super [W] +c -c -super []");
    b.keys.plain(false);

    CKeyMap    bad;
    const auto PROBLEMS = bad.add("super+left home\ncommand = c\nsuper+wrong = home\nsuper+c = nope\ngroup two names = x\n");
    Bench::say("mistakes are named", std::to_string(std::ranges::count(PROBLEMS, '\n')), "5");
    CKeyMap one;
    one.add("group a = x y*\ngroup a = a z\na b: super+left = up\ncommand a = alt\n");
    std::string who;
    for (const char* app : {"x", "yes", "z", "b", "a"})
        who += std::string(one.rule(app, *parseChord("super+left")) ? "1" : "0") + (one.command(app) == MOD_ALT ? "1 " : "0 ");
    Bench::say("groups grow and stand for their apps", who, "11 11 11 10 00 ");
    std::cout << (failed ? std::to_string(failed) + " failed.\n" : "All passed.\n");
    return failed != 0;
}
