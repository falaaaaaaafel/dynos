// From cells to what the graphics card draws: letters become pictures, styles become colours, and what is selected,
// found or pointed at gets its ground.
#pragma once
#include "Finder.hpp"
#include "Sheet.hpp"
#include "Theme.hpp"

struct Range {                           // from one place to before the other
    Place from, to;
    bool  block = false;                 // a rectangle: the columns from `left` to before `right` of these rows
    int   left = 0, right = 0;
    bool  there() const { return from.there() && (from < to || block); }
    bool  operator==(const Range&) const = default;
};

struct Page {
    Theme                   theme;
    Range                   selection, pointed;
    const std::vector<Hit>* hits    = nullptr;
    Hit                     current;     // the one that is looked at
    bool                    inverse = false;

    // One row of `cols` cells; `count` of them are there.
    void set(Ready* out, int cols, Place from, const Cell* cells, int count, Glyphs& glyphs) const;

    // "Ctrl+C" as a Mac writes it: ⌃C. Every letter keeps its cell, so nothing moves; what is selected and copied is the text.
    // In other apps the fonts do this (sign-keys), and there it is ⌘. In a terminal Control is Control.
    static void name(std::u32string& runes);

  private:
    void cover(std::vector<QRgb>& ground, Place from, const Range& range, QRgb colour) const;
};
