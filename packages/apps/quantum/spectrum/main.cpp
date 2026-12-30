// spectrum: what this computer is, in a few quiet lines beside the logo of dynOS. The light of a star says what it is made
// of; this says it of a computer. Quantum draws it (qml/Portrait.qml); any other terminal gets the lines alone.
#include "Facts.hpp"

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/ioctl.h>
#include <unistd.h>

static constexpr int NAME = 12, SIDE = 23, NEEDS = 62; // letters: a name, the room for the logo, the whole

static int letters(const std::string& s) { return int(std::count_if(s.begin(), s.end(), [](char c) { return (c & 0xc0) != 0x80; })); }

static std::string encoded(const std::string& s) {
    std::string out;
    for (const char c : s) {
        char text[4];
        snprintf(text, sizeof text, "%%%02X", static_cast<unsigned char>(c));
        out += isalnum(static_cast<unsigned char>(c)) || c == ' ' ? std::string(1, c) : text;
    }
    return out;
}

int main(int argc, char** argv) {
    bool        plain = getenv("NO_COLOR") && *getenv("NO_COLOR"), whole = false;
    std::string root;
    for (int i = 1; i < argc; ++i) {
        const std::string word = argv[i];
        if (word == "--all") whole = true;
        else if (word == "--plain") plain = true;
        else if (word == "--root" && i + 1 < argc) root = argv[++i];
        else {
            const bool help = word == "--help" || word == "-h";
            fputs("Usage: spectrum [--all] [--plain]\n\nShows what this computer is and how it is doing.\n"
                  "  --all     everything that it knows\n  --plain   only the text\n", help ? stdout : stderr);
            return help ? 0 : 2;
        }
    }
    const Facts facts  = factsOf(root);
    winsize     size{};
    const bool  styled = !plain && isatty(1) && !ioctl(1, TIOCGWINSZ, &size) && size.ws_col;
    const auto  line   = [&](const std::string& name, const std::string& value) {
        return (styled ? "\x1b[2m" : "") + name + (styled ? "\x1b[22m" : "") + std::string(size_t(std::max(1, NAME - letters(name))), ' ') + value;
    };
    if (whole) {
        for (const Fact& f : facts.rows)
            puts(line(f.name, f.value + (f.note.empty() ? "" : ", " + f.note)).c_str());
        if (!facts.remark.empty())
            printf("\n%s\n", facts.remark.c_str());
        return 0;
    }

    // Five lines. What a computer does not have, a battery perhaps, makes room for the next.
    std::vector<std::string> lines{(styled ? "\x1b[1m" : "") + facts.name + (styled ? "\x1b[22;2m " : " ") + facts.version + (styled ? "\x1b[22m" : "")};
    std::string              words = encoded(facts.name) + ";" + encoded(facts.version);
    for (const char* name : {"Computer", "Processor", "Memory", "Disk", "Battery", "Awake", "Graphics", "Display", "Kernel"})
        for (const Fact& f : facts.rows)
            if (f.name == name && lines.size() < 6) {
                const std::string value = f.brief.empty() ? f.value : f.brief;
                lines.push_back(line(f.name, value));
                words += ";" + encoded(f.name) + ";" + encoded(value);
            }
    const int   rows = int(lines.size()) + 4;        // one above and three below
    const char* who  = getenv("TERM_PROGRAM");
    std::string out;
    if (styled && who && !strcmp(who, "Quantum") && size.ws_col >= NEEDS && size.ws_row > rows && !getenv("TMUX") && !getenv("SSH_TTY")) {
        const std::string back = "\x1b[" + std::to_string(rows) + "A";
        out = std::string(size_t(rows), '\n') + back;  // the room is there before the picture
        out += "\x1b]7717;portrait;" + std::to_string(rows) + ";" + std::to_string(NEEDS) + ";" + words + "\x1b\\\n";
        for (const std::string& each : lines)
            out += std::string(SIDE, ' ') + each + "\n";
        out += "\n\n\n";
    } else
        for (const std::string& each : lines)
            out += each + "\n";
    fwrite(out.data(), 1, out.size(), stdout);
    return 0;
}
