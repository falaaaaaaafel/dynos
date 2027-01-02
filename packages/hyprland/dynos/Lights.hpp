// Every window of dynOS has the three lights: close, minimize, zoom. Most apps leave the title bar to us (titlebars.cpp).
// Of those that draw one themselves only some know our lights; the others get our bar above their own.
#pragma once
#include <filesystem>
#include <format>
#include <fstream>
#include <functional>
#include <iterator>
#include <string>
#include <string_view>

namespace Dynos {
    // What the kernel says of a running app.
    struct Program {
        std::string                             exe;       // as the app sees it, also in a sandbox
        std::string                             libraries; // everything it has loaded, one line each
        std::function<bool(const std::string&)> there;     // is there such a file, as the app sees it?
    };

    // Does this app, which draws its own title bar, draw our lights into it?
    //   Firefox, Thunderbird   /usr/share/dynos/firefox/lights.css, only for those of the system
    //   Chromium, its family   asks GTK (initial_preferences, which name-apps gives the family too); who leaves the look of GTK gets its own buttons, but never
    //                          two bars. Not what is built on Electron: that may have no buttons at all.
    //   GTK                    gtk.css, which DynoShell writes (TitleBars.js)
    inline bool drawsLights(const Program& app) {
        constexpr std::string_view GONE   = " (deleted)";      // it was updated while it runs
        std::string                exe    = app.exe.ends_with(GONE) ? app.exe.substr(0, app.exe.size() - GONE.size()) : app.exe;
        const std::string          folder = exe.substr(0, exe.rfind('/') + 1);
        const auto                 loaded = [&](std::string_view name) { return app.libraries.contains(name); };

        if (exe == "/usr/lib/firefox/firefox" || exe == "/usr/lib/thunderbird/thunderbird" || exe == "/usr/lib/chromium/chromium")
            return !app.there("/.flatpak-info");
        for (const std::string_view browser : {"chromium", "chrome", "brave", "msedge"})
            if (exe.substr(folder.size()) == browser && app.there(folder + "chrome_100_percent.pak"))
                return !app.there("/.flatpak-info");
        // These load GTK too, but only to open files with it.
        if (loaded("/libxul.so") || loaded("/libcef.so") || loaded("/libjvm.so") || loaded("/libQt5Core.so") || loaded("/libQt6Core.so") || app.there(folder + "chrome_100_percent.pak"))
            return false;
        return loaded("/libgtk-3.so") || loaded("/libgtk-4.so");
    }

    inline bool drawsLights(pid_t pid) {
        const std::string at = std::format("/proc/{}/", pid);
        std::error_code   none;
        std::ifstream     maps(at + "maps");
        return drawsLights(Program{
            .exe       = std::filesystem::read_symlink(at + "exe", none).string(),
            .libraries = std::string(std::istreambuf_iterator<char>(maps), {}),
            .there     = [&](const std::string& path) { return std::filesystem::exists(at + "root" + path, none); },
        });
    }
}
