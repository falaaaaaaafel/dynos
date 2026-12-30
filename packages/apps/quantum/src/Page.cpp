#include "Page.hpp"
#include "Paper.hpp"

#include <algorithm>

static QRgb between(QRgb a, QRgb b, int share) {                 // share of b, of 256
    const auto mix = [&](int x, int y) { return (x * (256 - share) + y * share) >> 8; };
    return qRgb(mix(qRed(a), qRed(b)), mix(qGreen(a), qGreen(b)), mix(qBlue(a), qBlue(b)));
}

// Which columns of the row that begins at `row` lie between two places.
static std::pair<int, int> columns(Place row, int cols, Place from, Place to) {
    const auto at = [&](Place p) { return p.line < row.line ? 0 : p.line > row.line ? cols : std::clamp(p.cell - row.cell, 0, cols); };
    return {at(from), at(to)};
}

// Two letters of these make the flag of a country, but the terminal counts them as two.
static bool isFlag(char32_t rune) { return rune >= 0x1f1e6 && rune <= 0x1f1ff; }

// 0 in `ground` is nothing special: these colours are never fully clear.
void Page::cover(std::vector<QRgb>& ground, Place row, const Range& range, QRgb colour) const {
    if (!range.there())
        return;
    const int cols     = int(ground.size());
    auto [left, right] = columns(row, cols, range.from, range.to);
    if (range.block) {
        const bool within = Place{row.line, row.cell + cols} > range.from && row <= range.to;
        left              = within ? std::min(range.left, cols) : 0;
        right             = within ? std::min(range.right, cols) : 0;
    }
    for (int x = left; x < right; ++x)
        ground[x] = colour;
}

void Page::name(std::u32string& runes) {
    struct Key { std::u32string_view word; char32_t sign; };
    static constexpr Key KEYS[] = {{U"ctrl", U'⌃'}, {U"control", U'⌃'}, {U"alt", U'⌥'}, {U"shift", U'⇧'}};
    const auto low    = [&](size_t i) { return i < runes.size() && runes[i] < 128 ? char32_t(QChar::toLower(runes[i])) : i < runes.size() ? runes[i] : U' '; };
    const auto letter = [&](size_t i) { return low(i) == U'_' || QChar::isLetterOrNumber(low(i)); };
    for (size_t from = 0; from < runes.size(); ++from) {
        if (const char32_t c = low(from); (c != U'c' && c != U'a' && c != U's') || (from && letter(from - 1)))
            continue;
        size_t         at = from;
        bool           control = false, joined = true, word = false;
        std::u32string signs;
        while (joined) {                                         // Ctrl+Shift+
            const auto key = std::find_if(std::begin(KEYS), std::end(KEYS), [&](const Key& k) {
                for (size_t i = 0; i < k.word.size(); ++i)
                    if (low(at + i) != k.word[i])
                        return false;
                return !letter(at + k.word.size());
            });
            if (key == std::end(KEYS))
                break;
            const size_t   end  = at + key->word.size();
            const char32_t join = low(end);
            word    = key->word == U"control";
            joined  = (join == U'+' || (join == U'-' && (control || key->word == U"ctrl"))) && low(end + 1) != U' ' && low(end + 1) != Rune::EMPTY;
            if (word && !joined)                                 // the word by itself is only a word
                break;
            control = control || key->sign == U'⌃';
            signs += key->sign;
            at = end + joined;
        }
        if (signs.empty() || (!control && !joined))
            continue;
        const bool alone = !joined && signs.size() == 1;         // in the middle of its word; else before the key
        std::ranges::sort(signs, {}, [](char32_t s) { return s == U'⌃' ? 0 : s == U'⌥' ? 1 : 2; });
        const size_t place = alone ? from + 1 : at - signs.size();
        for (size_t i = from; i < at; ++i)
            runes[i] = i >= place && i < place + signs.size() ? signs[i - place] : U' ';
        from = at ? at - 1 : 0;
    }
}

void Page::set(Ready* out, int cols, Place row, const Cell* cells, int count, Glyphs& glyphs) const {
    thread_local std::vector<QRgb> special;
    special.assign(cols, 0);
    if (hits && !hits->empty()) {
        auto hit = std::lower_bound(hits->begin(), hits->end(), Hit{row, 0});
        if (hit != hits->begin() && (hit - 1)->to() > row)       // began in the row above
            --hit;
        for (; hit != hits->end() && hit->from < Place{row.line, row.cell + cols}; ++hit)
            cover(special, row, {hit->from, hit->to()}, hit->from == current.from ? theme.current.rgb() : theme.hit.rgb());
    }
    cover(special, row, selection, theme.selection.rgb());
    const auto [linkFrom, linkTo] = pointed.there() ? columns(row, cols, pointed.from, pointed.to) : std::pair{0, 0};

    thread_local std::u32string runes;
    runes.resize(count);
    std::transform(cells, cells + count, runes.begin(), [](const Cell& c) { return c.rune; });
    name(runes);

    const Palette&  p = theme.palette;
    Glyphs::Picture wide;
    bool            flag = false;                                // its right half comes next
    for (int x = 0; x < cols; ++x) {
        Cell         cell = x < count ? cells[x] : Cell{};
        const Paint& s    = cell.style;
        Ready        r;
        cell.rune         = x < count ? runes[x] : Rune::EMPTY;
        const bool   turned = s.has(Paint::Inverse) != inverse;
        QRgb         text = ink(s.fg, p.text, p), ground = ink(s.bg, p.ground, p);
        bool         clear = !s.bg;                              // the ground of the window shows through
        if (turned) {
            std::swap(text, ground);
            clear = false;
        }
        if (special[x]) {
            ground = special[x];
            clear  = false;
            // What is found has a strong colour of its own, so its letters are as dark or as light as they have to be.
            if (qAbs(qGray(ground) - qGray(text)) < 90)
                text = qGray(ground) > 128 ? qRgb(0, 0, 0) : qRgb(255, 255, 255);
        }
        if (s.has(Paint::Dim))
            text = between(text, ground, 115);

        const bool half = isFlag(cell.rune) && x + 1 < count && isFlag(cells[x + 1].rune) && !flag;
        if (cell.rune == Rune::TAIL || std::exchange(flag, half)) {
            if (wide.tile)
                ++wide.tile;
        } else if (half) {
            const uint32_t both[] = {cell.rune, cells[x + 1].rune};
            wide                  = glyphs.of(Rune::of(both, 2), false, false, 2);
        } else if (s.has(Paint::Hidden))
            wide = {};
        else
            wide = glyphs.of(cell.rune, s.has(Paint::Bold), s.has(Paint::Italic), x + 1 < count && cells[x + 1].rune == Rune::TAIL ? 2 : 1);
        r.tile[0] = uint8_t(wide.tile);
        r.tile[1] = uint8_t(wide.tile >> 8);
        r.marks   = uint8_t(wide.colour | (x >= linkFrom && x < linkTo ? int(Paint::Single) : int(s.under())) << 1 | (s.has(Paint::Strike) ? Ready::Strike : 0) |
                          (s.has(Paint::Overline) ? Ready::Overline : 0) | (s.has(Paint::Blink) ? Ready::Blink : 0));
        r.text    = bytesOf(text, wide.colour && s.has(Paint::Dim) ? 140 : 255);
        r.ground  = bytesOf(ground, clear ? 0 : 255);
        r.line    = bytesOf(s.line ? ink(s.line, text, p) : text);
        out[x]    = r;
    }
}
