// Which apps draw our three lights themselves? c++ -std=c++23 -I../dynos lights-test.cpp
#include "Lights.hpp"
#include <iostream>
#include <set>

int main() {
    int        failed = 0, count = 0;
    const auto is     = [&](const char* what, bool wanted, std::string exe, std::initializer_list<const char*> libraries, std::set<std::string> files = {}) {
        std::string maps = "55d0c0000000-55d0c0001000 r--p 00000000 00:1b 1 " + exe + "\n";
        for (const char* l : libraries)
            maps += std::string("7f0000000000-7f0000001000 r-xp 00000000 00:1b 2                  /usr/lib/") + l + "\n";
        ++count;
        if (Dynos::drawsLights({.exe = exe, .libraries = maps, .there = [&](const std::string& path) { return files.contains(path); }}) != wanted)
            std::cout << "FAILED " << what << (++failed, "") << "\n";
    };
    is("GTK 4", true, "/usr/bin/gnome-text-editor", {"libgtk-4.so.1.2200.0", "libadwaita-1.so.0"});
    is("GTK 3 in Python", true, "/usr/bin/python3.14", {"libgtk-3.so.0.2411.0"});
    is("GTK in a sandbox", true, "/app/bin/fragments", {"x86_64-linux-gnu/libgtk-4.so.1"}, {"/.flatpak-info"});
    is("Firefox", true, "/usr/lib/firefox/firefox", {"firefox/libxul.so", "libgtk-3.so.0"});
    is("Firefox, updated while it runs", true, "/usr/lib/firefox/firefox (deleted)", {"firefox/libxul.so", "libgtk-3.so.0"});
    is("Thunderbird", true, "/usr/lib/thunderbird/thunderbird", {"thunderbird/libxul.so", "libgtk-3.so.0"});
    is("Chromium", true, "/usr/lib/chromium/chromium", {"libgtk-3.so.0"}, {"/usr/lib/chromium/chrome_100_percent.pak"});
    is("another Firefox", false, "/opt/zen-browser-bin/zen-bin", {"libxul.so", "libgtk-3.so.0"});
    is("Firefox in a sandbox", false, "/app/lib/firefox/firefox", {"firefox/libxul.so", "libgtk-3.so.0"}, {"/.flatpak-info"});
    is("Chrome", true, "/opt/google/chrome/chrome", {"libgtk-3.so.0"}, {"/opt/google/chrome/chrome_100_percent.pak"});
    is("Brave", true, "/opt/brave-bin/brave", {"libgtk-3.so.0"}, {"/opt/brave-bin/chrome_100_percent.pak"});
    is("Chrome in a sandbox", false, "/app/extra/chrome", {"libgtk-3.so.0"}, {"/app/extra/chrome_100_percent.pak", "/.flatpak-info"});
    is("an app on Electron", false, "/opt/visual-studio-code/code", {"libgtk-3.so.0"}, {"/opt/visual-studio-code/chrome_100_percent.pak"});
    is("Electron", false, "/usr/lib/electron39/electron", {"libgtk-3.so.0"}, {"/usr/lib/electron39/chrome_100_percent.pak"});
    is("Steam", false, "/home/u/.local/share/Steam/ubuntu12_64/steamwebhelper", {"libcef.so", "libgtk-3.so.0"});
    is("Qt with the file window of GTK", false, "/usr/bin/telegram-desktop", {"libQt6Core.so.6", "libgtk-3.so.0"});
    is("Java", false, "/opt/idea/jbr/bin/java", {"server/libjvm.so", "libgtk-3.so.0"});
    is("a game", false, "/usr/bin/game", {"libSDL3.so.0"});
    is("nothing known", false, "", {});
    is("a program that is gone", false, "", {}, {});
    std::cout << count << " apps, " << failed << " wrong\n";
    return failed != 0;
}
