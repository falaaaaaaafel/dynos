// One cell of the screen, and what a program can say about how it looks.
#pragma once
#include <QString>
#include <cstdint>
#include <vector>

// A colour is 0 (the theme's own), one of the 256 of the terminal, or red, green and blue.
namespace Ink {
    constexpr uint32_t NAMED = 1u << 24, TRUE = 2u << 24;
    constexpr uint32_t named(int index) { return NAMED | uint32_t(index & 255); }
    constexpr uint32_t rgb(int r, int g, int b) { return TRUE | uint32_t(r & 255) << 16 | uint32_t(g & 255) << 8 | uint32_t(b & 255); }
}

struct Paint {
    enum Flag : uint32_t { Bold = 1, Dim = 2, Italic = 4, Blink = 8, Inverse = 16, Hidden = 32, Strike = 64, Overline = 128, Kept = 256 };
    enum Under : uint32_t { None, Single, Double, Curly, Dotted, Dashed };

    uint32_t fg = 0, bg = 0, line = 0; // line: of the underline, 0 is that of the text
    uint32_t flags = 0;
    uint32_t link  = 0;                // of OSC 8, see Screen::link

    bool     has(Flag f) const { return flags & f; }
    void     set(uint32_t f, bool on) { flags = on ? flags | f : flags & ~f; }
    Under    under() const { return Under(flags >> 12 & 7); }
    void     setUnder(uint32_t kind) { flags = (flags & ~(7u << 12)) | (kind & 7) << 12; }
    bool     operator==(const Paint&) const = default;
};

// A rune is a code point, or, with the highest bit set, a letter with its marks (see Rune::of).
namespace Rune {
    constexpr char32_t EMPTY = 0; // nothing was ever written here
    constexpr char32_t TAIL  = 1; // the right half of a wide one
    constexpr char32_t GROUP = 0x80000000;
    char32_t           of(const uint32_t* points, int count);
    QString            text(char32_t rune); // nothing for EMPTY and TAIL
}

struct Cell {
    char32_t rune = Rune::EMPTY;
    Paint    style;
    bool     blank() const { return (rune == Rune::EMPTY || rune == ' ') && style == Paint{}; }
    bool     operator==(const Cell&) const = default;
};
using Cells = std::vector<Cell>;

// A place in the text that stays the same when the window gets another width: a line and a cell of it.
// Lines are counted from the start of the session; one line may take several rows.
struct Place {
    qint64 line = -1;
    int    cell = 0;
    bool   there() const { return line >= 0; }
    auto   operator<=>(const Place&) const = default;
};
