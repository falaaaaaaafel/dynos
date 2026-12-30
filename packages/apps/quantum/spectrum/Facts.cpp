#include "Facts.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <optional>
#include <regex>
#include <sstream>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <unistd.h>

namespace fs = std::filesystem;

static std::string line(const std::string& path) {
    std::ifstream f(path);
    std::string   s;
    std::getline(f, s);
    while (!s.empty() && isspace(static_cast<unsigned char>(s.back())))
        s.pop_back();
    return s;
}
static std::optional<double> number(const std::string& path) {
    const std::string s = line(path);
    char*             end;
    const double      v = std::strtod(s.c_str(), &end);
    return s.empty() || end == s.c_str() ? std::nullopt : std::optional(v);
}
static std::vector<fs::path> inside(const std::string& folder) {
    std::vector<fs::path> out;
    std::error_code       wrong;
    for (fs::directory_iterator i(folder, wrong), end; !wrong && i != end; i.increment(wrong))
        out.push_back(i->path());
    std::sort(out.begin(), out.end());
    return out;
}
static std::string number(double v, int digits) {
    char text[32];
    snprintf(text, sizeof text, "%.*f", digits, v);
    return text;
}

std::string lasting(double seconds) {
    const long m = std::lround(seconds / 60);
    if (m < 60) return std::to_string(m) + " min";
    if (m < 24 * 60) return std::to_string(m / 60) + " h" + (m % 60 ? " " + std::to_string(m % 60) + " min" : "");
    const long h = m / 60;
    return std::to_string(h / 24) + (h / 24 == 1 ? " day" : " days") + (h % 24 ? " " + std::to_string(h % 24) + " h" : "");
}

std::string amount(double bytes) {
    const double gb = bytes / 1073741824;
    return gb < 1 ? number(bytes / 1048576, 0) + " MB" : number(gb, gb < 100 ? 1 : 0) + " GB";
}

std::string shortened(std::string s) {
    for (const char* noise : {R"(\((R|TM|C)\))", R"(\s+(CPU|Processor)\b.*)", R"(\s*@.*)", R"(\s+\d+-Core\b.*)", R"(\s+with\b.*)", R"(^(\d+th Gen )?Intel )", R"(^AMD )"})
        s = std::regex_replace(s, std::regex(noise), "");
    return std::regex_replace(s, std::regex(R"(\s+)"), " ");
}

// What Apple calls it, and what it weighs in kg.
struct Mac { const char *model, *name; double mass; };
static constexpr Mac MACS[] = {
    {"MacBookPro15,1", "MacBook Pro 15-inch, 2018–2019", 1.83}, {"MacBookPro15,2", "MacBook Pro 13-inch, 2018–2019", 1.37},
    {"MacBookPro15,3", "MacBook Pro 15-inch, 2019", 1.83}, {"MacBookPro15,4", "MacBook Pro 13-inch, 2019", 1.37},
    {"MacBookPro16,1", "MacBook Pro 16-inch, 2019", 2.0}, {"MacBookPro16,2", "MacBook Pro 13-inch, 2020", 1.4},
    {"MacBookPro16,3", "MacBook Pro 13-inch, 2020", 1.4}, {"MacBookPro16,4", "MacBook Pro 16-inch, 2019", 2.0},
    {"MacBookAir8,1", "MacBook Air, 2018", 1.25}, {"MacBookAir8,2", "MacBook Air, 2019", 1.25}, {"MacBookAir9,1", "MacBook Air, 2020", 1.29},
};

static std::map<std::string, std::string> settings(const std::string& path) { // NAME="value"
    std::map<std::string, std::string> out;
    std::ifstream f(path);
    for (std::string s; std::getline(f, s);)
        if (const size_t at = s.find('='); at != std::string::npos) {
            std::string v = s.substr(at + 1);
            if (v.size() > 1 && (v[0] == '"' || v[0] == '\''))
                v = v.substr(1, v.size() - 2);
            out[s.substr(0, at)] = v;
        }
    return out;
}

static std::string shell(const std::string& root) {
    const std::string at = root + "/proc/" + std::to_string(getppid());
    std::string       name = line(at + "/comm"), version;
    if (name != "bash" && name != "zsh" && name != "fish" && name != "nu" && name != "dash" && name != "sh")
        name = fs::path(getenv("SHELL") ? getenv("SHELL") : "").filename(); // called by something else than a shell
    std::error_code wrong;
    const fs::path  program = fs::read_symlink(at + "/exe", wrong);
    if (!wrong && program.filename() == name)
        if (FILE* told = popen(("'" + program.string() + "' --version 2>/dev/null").c_str(), "r")) {
            char text[256] = "";
            if (!fgets(text, sizeof text, told))
                *text = 0;
            pclose(told);
            std::cmatch found;
            if (std::regex_search(text, found, std::regex(R"((\d+\.\d+(\.\d+)?))")))
                version = " " + found[1].str();
        }
    return name.empty() ? "" : name + version;
}

static std::string graphics(const std::string& root) {
    std::string out;
    for (const auto& card : inside(root + "/sys/bus/pci/devices")) {
        if (line(card / "class").rfind("0x03", 0) != 0)
            continue;
        const std::string maker = line(card / "vendor"), part = line(card / "device");
        if (maker.size() < 6 || part.size() < 6)
            continue;
        std::ifstream names(root + "/usr/share/hwdata/pci.ids");
        bool          here = false;
        for (std::string s; std::getline(names, s);) {
            if (s.empty() || s[0] == '#')
                continue;
            if (s[0] != '\t') {
                if (here)
                    break;
                here = s.compare(0, 4, maker, 2, 4) == 0;
            } else if (here && s[1] != '\t' && s.compare(1, 4, part, 2, 4) == 0) {
                const size_t a = s.rfind('['), b = s.rfind(']'); // the name that is sold stands in brackets
                out += (out.empty() ? "" : ", ") + (a != std::string::npos && b > a ? s.substr(a + 1, b - a - 1) : s.substr(7));
                break;
            }
        }
    }
    return out;
}

// “3.1 of 7.6 GB”: the unit once, if it is the same.
static std::string partOf(double part, double all) {
    std::string  a = amount(part);
    const auto   b = amount(all);
    const size_t at = a.rfind(' ');
    if (at != std::string::npos && b.size() > a.size() - at && b.compare(b.size() - (a.size() - at), std::string::npos, a, at) == 0)
        a.resize(at);
    return a + " of " + b;
}

Facts factsOf(const std::string& root) {
    Facts      all;
    const auto add = [&](std::string name, std::string value, std::string note = {}, std::string brief = {}) {
        if (!value.empty())
            all.rows.push_back({std::move(name), std::move(value), std::move(note), std::move(brief)});
    };

    auto        system = settings(root + "/etc/os-release");
    std::string which  = system["VERSION"].empty() ? system["VERSION_ID"] : system["VERSION"];
    std::erase_if(which, [](char c) { return c == '(' || c == ')'; }); // “1.0 (Newton)”
    static const std::regex named(R"(([\d.]+) (\w.*))");
    all.name    = system["NAME"].empty() ? system["PRETTY_NAME"] : system["NAME"];
    all.version = std::regex_replace(which, named, "$2 $1");
    add("System", system["NAME"].empty() ? system["PRETTY_NAME"] : system["NAME"] + (which.empty() ? "" : " " + which));

    const std::string model = line(root + "/sys/class/dmi/id/product_name");
    const Mac*        mac   = std::find_if(std::begin(MACS), std::end(MACS), [&](const Mac& m) { return model == m.model; });
    mac                     = mac == std::end(MACS) ? nullptr : mac;
    add("Computer", mac ? mac->name : model, {}, mac ? std::string(mac->name).substr(0, std::string(mac->name).find(',')) : "");

    utsname kernel{};
    uname(&kernel);
    const std::string release = line(root + "/proc/sys/kernel/osrelease");
    add("Kernel", "Linux " + (release.empty() ? std::string(kernel.release) : release));

    const auto awake = number(root + "/proc/uptime");
    if (awake)
        add("Awake", lasting(*awake));

    int         packages = 0;
    std::string compositor;
    for (const auto& p : inside(root + "/var/lib/pacman/local")) {
        std::smatch       found;
        const std::string name = p.filename();
        if (name == "ALPM_DB_VERSION")
            continue;
        ++packages;
        if (std::regex_match(name, found, std::regex(R"((dynos-)?hyprland-(\d[\w.]*)-[\d.]+)")))
            compositor = "Hyprland " + found[2].str();
    }
    const size_t flats = inside(root + "/var/lib/flatpak/app").size();
    if (packages)
        add("Packages", std::to_string(packages), flats ? std::to_string(flats) + " Flatpak" : "");
    add("Shell", shell(root));
    const char* desktop = getenv("XDG_CURRENT_DESKTOP");
    if (!compositor.empty())
        add("Desktop", "DynoShell", compositor);
    else if (desktop)
        add("Desktop", desktop);

    std::string screens;
    for (const auto& s : inside(root + "/sys/class/drm"))
        if (line(s / "status") == "connected")
            if (std::string mode = line(s / "modes"); !mode.empty())
                screens += (screens.empty() ? "" : ", ") + std::regex_replace(mode, std::regex("x"), " × ");
    add("Display", screens);

    std::ifstream cpu(root + "/proc/cpuinfo");
    std::string   processor;
    int           threads = 0, cores = 0;
    for (std::string s; std::getline(cpu, s);)
        if (s.rfind("model name", 0) == 0 && ++threads == 1)
            processor = shortened(s.substr(s.find(':') + 2));
        else if (s.rfind("cpu cores", 0) == 0)
            cores = std::atoi(s.c_str() + s.find(':') + 1);
    std::string how = threads ? std::to_string(threads) + (threads == 1 ? " thread" : " threads") : "";
    if (const auto top = number(root + "/sys/devices/system/cpu/cpu0/cpufreq/cpuinfo_max_freq"))
        how += ", " + number(*top / 1e6, 1) + " GHz";
    for (const auto& h : inside(root + "/sys/class/hwmon"))
        if (const std::string name = line(h / "name"); name == "coretemp" || name == "k10temp")
            if (const auto heat = number(h / "temp1_input"))
                how += ", " + number(*heat / 1000, 0) + " °C";
    add("Processor", processor, how, std::regex_replace(processor, std::regex(R"(^(Core i\d)-\w+$)"), "$1") + (cores ? ", " + std::to_string(cores) + (cores == 1 ? " core" : " cores") : ""));
    add("Graphics", graphics(root));

    std::ifstream memory(root + "/proc/meminfo");
    double        total = 0, free = 0;
    for (std::string s; std::getline(memory, s);) {
        std::istringstream in(s);
        std::string        name;
        double             kb = 0;
        in >> name >> kb;
        (name == "MemTotal:" ? total : name == "MemAvailable:" ? free : kb) = kb;
    }
    if (total > 0)
        add("Memory", partOf((total - free) * 1024, total * 1024));
    if (struct statvfs disk; !statvfs((root + "/").c_str(), &disk) && disk.f_blocks) {
        const double size = double(disk.f_blocks) * double(disk.f_frsize), left = double(disk.f_bavail) * double(disk.f_frsize);
        add("Disk", partOf(size - left, size));
    }

    for (const auto& b : inside(root + "/sys/class/power_supply")) {
        if (line(b / "type") != "Battery" || line(b / "scope") == "Device")
            continue; // that of a mouse
        // Some batteries count energy (µWh, µW), others charge (µAh, µA), and then the voltage makes the rest.
        const double volt  = number(b / "voltage_now").value_or(0) / 1e6;
        const auto   watt  = [&](const char* energy, const char* charge) -> double { const auto e = number(b / energy); return (e ? *e : number(b / charge).value_or(0) * volt) / 1e6; };
        const double now   = watt("energy_now", "charge_now"), full = watt("energy_full", "charge_full"), power = std::abs(watt("power_now", "current_now"));
        const auto   share = number(b / "capacity");
        if (!share)
            continue;
        const std::string state = line(b / "status");
        std::string       note;
        if (state == "Discharging" && power > 0.1)
            note = lasting(now / power * 3600) + " at " + number(power, 1) + " W";
        else if (state == "Charging" && power > 0.1)
            note = "full in " + lasting((full - now) / power * 3600);
        else if (state == "Full")
            note = "full";
        add("Battery", number(*share, 0) + " %", note);
        if (now > 0 && all.remark.empty()) {       // m g h = E
            const double mass = mac ? mac->mass : 1, high = now * 3600 / (mass * 9.80665) / 1000;
            all.remark = "The energy in this battery lifts " + std::string(mac ? "the whole computer " : "a kilogram ") + number(high, 1) + " km high.";
        }
    }
    if (all.remark.empty() && awake)
        all.remark = "Since it woke, light has gone " + (*awake < 499 ? number(*awake * 299792.458 / 1e6, 0) + " million km." : number(*awake / 499.005, *awake < 49900 ? 1 : 0) + " times the way from the Sun to here.");
    return all;
}
