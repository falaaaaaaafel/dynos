#include "Screen.hpp"

#include <algorithm>
#include <cstdlib>

// ---- the bridge to libvterm -----------------------------------------------------------------------
struct Vterm {
    static Screen& of(void* user) { return *static_cast<Screen*>(user); }
    // A saved place may lie outside a screen that has become smaller. libvterm corrects that, but does not say so.
    static int     cursor(VTermPos to, VTermPos, int, void* u) {
        Screen& s  = of(u);
        s.m_cursor = {std::clamp(to.row, 0, s.m_rows - 1), std::clamp(to.col, 0, s.m_cols - 1)};
        return 1;
    }
    static int     pen(void* u) { of(u).m_pen = {}; return 1; }
    static int     bell(void* u) { of(u).m_ears.rang(); return 1; }
    static int     clear(void* u) { of(u).drop(); return 1; }

    static const VTermStateCallbacks   state;
    static const VTermStateFallbacks   others;
    static const VTermSelectionCallbacks clipboard;
    static const VTermAllocatorFunctions memory;
};
const VTermStateCallbacks Vterm::state = {
    .putglyph    = [](VTermGlyphInfo* g, VTermPos at, void* u) { of(u).put(*g, at); return 1; },
    .movecursor  = cursor,
    .scrollrect  = [](VTermRect r, int down, int right, void* u) { return int(of(u).scroll(r, down, right)); },
    .moverect    = [](VTermRect to, VTermRect from, void* u) { of(u).move(to, from); return 1; },
    .erase       = [](VTermRect r, int selective, void* u) { of(u).erase(r, selective); return 1; },
    .initpen     = pen,
    .setpenattr  = nullptr,      // colours are read in look()
    .settermprop = [](VTermProp p, VTermValue* v, void* u) { return int(of(u).property(p, *v)); },
    .bell        = bell,
    .resize      = [](int rows, int cols, VTermStateFields* f, void* u) { of(u).reflow(cols, rows, *f); return 1; },
    .setlineinfo = nullptr,      // lines of double height are not drawn
    .sb_clear    = clear,
};
const VTermStateFallbacks Vterm::others = {
    .control = nullptr, .csi = nullptr,
    .osc = [](int command, VTermStringFragment part, void* u) { of(u).hear(command, part); return 1; },
    .dcs = nullptr, .apc = nullptr, .pm = nullptr, .sos = nullptr,
};
// There is no `query`: a program may put something into the clipboard, but never read it.
const VTermSelectionCallbacks Vterm::clipboard = {
    .set = [](VTermSelectionMask, VTermStringFragment part, void* u) { of(u).hear(52, part); return 1; }, .query = nullptr,
};
const VTermAllocatorFunctions Vterm::memory = {
    .malloc = [](size_t size, void*) { return calloc(1, size); }, .free = [](void* p, void*) { free(p); },
};

Screen::Screen(ScreenEars& ears, int cols, int rows, int history)
    : m_ears(ears), m_cols(std::max(cols, 2)), m_rows(std::max(rows, 1)), m_history(history) {
    const VTermBuilder builder{.ver = 0, .rows = m_rows, .cols = m_cols, .allocator = &Vterm::memory, .allocdata = nullptr, .outbuffer_len = 0, .tmpbuffer_len = 0};
    m_vt    = vterm_build(&builder);
    m_state = vterm_obtain_state(m_vt);
    m_history.setWidth(m_cols);
    m_main.assign(m_rows, Row{Cells(m_cols)});
    m_other = m_main;
    m_changed.assign(m_rows, true);
    vterm_set_utf8(m_vt, 1);
    vterm_output_set_callback(m_vt, [](const char* s, size_t n, void* u) { Vterm::of(u).m_ears.answer(QByteArray(s, qsizetype(n))); }, this);
    vterm_state_set_callbacks(m_state, &Vterm::state, this);
    vterm_state_set_unrecognised_fallbacks(m_state, &Vterm::others, this);
    vterm_state_set_selection_callbacks(m_state, &Vterm::clipboard, this, m_buffer, sizeof m_buffer);
    vterm_state_reset(m_state, 1);
}

void Row::fill(int from, int to, const Cell& with) {
    const bool empty = with == Cell{};
    std::fill(cells.begin() + from, cells.begin() + std::max(from, empty ? std::min(to, used) : to), with);
    used = !empty ? std::max(used, to) : to >= used ? std::min(used, from) : used;
}

int Row::length(bool goesOn) const {
    int n = used;
    while (n && (goesOn ? cells[n - 1] == Cell{} : cells[n - 1].blank()))
        --n;
    return n;
}

Screen::~Screen() { vterm_free(m_vt); }

void Screen::pass(const char* data, size_t size) {
    vterm_input_write(m_vt, data, size);
    ++m_version;
}

// ---- letters ------------------------------------------------------------------------------------------
void Screen::touch(int from, int to) {
    std::fill(m_changed.begin() + std::clamp(from, 0, m_rows), m_changed.begin() + std::clamp(to, 0, m_rows), true);
}

bool Screen::takeChanged(int r) {
    return std::exchange(m_changed[r], false);
}

void Screen::put(const VTermGlyphInfo& glyph, VTermPos at) {
    const int wide = glyph.width;
    if (at.row < 0 || at.row >= m_rows || at.col < 0 || wide < 1 || at.col + wide > m_cols)
        return;
    int count = 0;
    while (count < 32 && glyph.chars[count])
        ++count;
    Row& row = grid()[at.row];
    if (at.col == 0)
        row.wrapped = vterm_state_get_lineinfo(m_state, at.row)->continuation;
    if (row.hidden)
        fold(place(at.row, 0).line, place(at.row, 0).line + 1, false);
    Cell* cell = &row.cells[at.col];
    // Half of a wide letter cannot stay.
    if (cell->rune == Rune::TAIL && at.col > 0)
        cell[-1].rune = ' ';
    if (at.col + wide < m_cols && cell[wide].rune == Rune::TAIL)
        cell[wide].rune = ' ';
    m_last  = Rune::of(glyph.chars, count);
    *cell   = {m_last, m_pen};
    cell->style.set(Paint::Kept, glyph.protected_cell);
    for (int i = 1; i < wide; ++i)
        cell[i] = {Rune::TAIL, cell->style};
    row.used = std::max(row.used, at.col + wide);
    m_changed[at.row] = true;
}

void Screen::erase(VTermRect r, bool selective) {
    r.start_row = std::max(r.start_row, 0);
    r.end_row   = std::min(r.end_row, m_rows);
    r.start_col = std::max(r.start_col, 0);
    r.end_col   = std::min(r.end_col, m_cols);
    if (r.start_row >= r.end_row || r.start_col >= r.end_col)
        return;
    if (r.start_col == 0 && r.end_col == m_cols && !m_alternate) {
        const Place from = place(r.start_row, 0), to = place(r.end_row, 0);
        std::erase_if(m_commands, [&](const Command& c) { return c.ran() && c.prompt >= from && c.prompt < to; });
        std::erase_if(m_pictures, [&](const Picture& p) { return p.at >= from && p.at < to; });
    }
    for (int y = r.start_row; y < r.end_row; ++y) {
        Row& row = grid()[y];
        if (row.cells[r.start_col].rune == Rune::TAIL && r.start_col > 0)
            row.cells[r.start_col - 1].rune = ' ';
        if (r.end_col < m_cols && row.cells[r.end_col].rune == Rune::TAIL)
            row.cells[r.end_col].rune = ' ';
        if (!selective)
            row.fill(r.start_col, r.end_col, blank());
        else
            for (int x = r.start_col; x < r.end_col; ++x)
                if (!row.cells[x].style.has(Paint::Kept))
                    row.fill(x, x + 1, blank());
    }
    if (r.end_col == m_cols)     // a line whose end is gone does not go on below
        for (int y = r.start_row + 1; y < std::min(r.end_row + 1, m_rows); ++y)
            grid()[y].wrapped = false;
    touch(r.start_row, r.end_row);
}

void Screen::keep(const Row& row, bool goesOn) {
    m_history.push(row.cells.data(), row.length(goesOn), row.wrapped, row.hidden);
}

bool Screen::scroll(VTermRect r, int down, int right) {
    const int height = r.end_row - r.start_row;
    if (r.start_row < 0 || r.end_row > m_rows || height <= 0 || r.start_col < 0 || r.end_col > m_cols || r.start_col >= r.end_col)
        return true;
    if (right || r.start_col > 0 || r.end_col < m_cols)
        return false;
    Grid&     all   = grid();
    const int count = std::min(std::abs(down), height);
    const auto from = all.begin() + r.start_row, to = all.begin() + r.end_row;
    if (down > 0) {
        if (r.start_row == 0 && !m_alternate)
            for (int y = 0; y < count; ++y)
                keep(all[y], y + 1 < m_rows && all[y + 1].wrapped);
        std::rotate(from, from + count, to);
    } else
        std::rotate(from, to - count, to);
    for (int y = 0; y < count; ++y) {
        Row& row = down > 0 ? *(to - 1 - y) : *(from + y);
        row.fill(0, m_cols, blank());
        row.wrapped = row.hidden = false;
    }
    touch(r.start_row, r.end_row);
    return true;
}

void Screen::move(VTermRect to, VTermRect from) {
    const int  height = from.end_row - from.start_row, width = from.end_col - from.start_col;
    const auto fits   = [&](const VTermRect& r) { return r.start_row >= 0 && r.start_col >= 0 && r.start_row + height <= m_rows && r.start_col + width <= m_cols; };
    if (height <= 0 || width <= 0 || !fits(to) || !fits(from))
        return;
    for (int i = 0; i < height; ++i) {
        const int    y = to.start_row > from.start_row ? height - 1 - i : i;
        const Row&   a = grid()[from.start_row + y];
        Row&         b = grid()[to.start_row + y];
        std::memmove(&b.cells[to.start_col], &a.cells[from.start_col], size_t(width) * sizeof(Cell));
        b.used = std::max(b.used, to.start_col + width);
    }
    touch(to.start_row, to.start_row + height);
}

// Everything above the prompt goes, as if it had scrolled away and been thrown away then: so what is left keeps its place.
void Screen::clear() {
    if (m_alternate)
        return;
    int top = m_cursor.row;
    if (!m_commands.empty() && !m_commands.back().ran())
        while (top > 0 && place(top, 0).line > m_commands.back().prompt.line)
            --top;
    while (top > 0 && m_main[top].wrapped)
        --top;
    const VTermPos at = m_cursor;
    say("\x1b[r");
    if (top)
        say(("\x1b[" + std::to_string(top) + "S").c_str());
    say(("\x1b[" + std::to_string(at.row - top + 1) + ";" + std::to_string(at.col + 1) + "H").c_str());
    m_top = 0;
    drop();
}

void Screen::drop() {
    m_history.clear(m_main[0].wrapped);
    std::erase_if(m_commands, [&](const Command& c) { return c.prompt.line < m_history.end(); });
    std::erase_if(m_pictures, [&](const Picture& p) { return p.at.line < m_history.end(); });
    m_main[0].wrapped = false;
    touch(0, m_rows);
}

// ---- another size ----------------------------------------------------------------------------------
void Screen::resize(int cols, int rows) {
    cols = std::clamp(cols, 2, 2000);
    rows = std::clamp(rows, 1, 1000);
    if (cols == m_cols && rows == m_rows)
        return;
    say("\x1b[?69l");            // libvterm does not look whether margins still fit
    if (m_top >= rows) {
        const VTermPos at = m_cursor;
        say("\x1b[r");
        say(("\x1b[" + std::to_string(at.row + 1) + ";" + std::to_string(at.col + 1) + "H").c_str());
        m_top = 0;
    }
    vterm_set_size(m_vt, rows, cols);
    vterm_state_get_cursorpos(m_state, &m_cursor);
    ++m_version;
}

void Screen::reflow(int cols, int rows, VTermStateFields& fields) {
    VTermPos& main = m_alternate ? m_mainCursor : fields.pos;
    rewrap(cols, rows, main);
    m_moved = m_alternate;
    m_cols  = cols;
    m_rows  = rows;
    m_other.resize(rows);
    for (Row& row : m_other) {
        if (int(row.cells.size()) > cols && row.cells[cols].rune == Rune::TAIL)
            row.cells[cols - 1].rune = ' ';
        row.cells.resize(cols);
        row.used = std::min(row.used, cols);
    }
    for (int i = 0; i < 2; ++i) {
        free(fields.lineinfos[i]);
        fields.lineinfos[i] = static_cast<VTermLineInfo*>(calloc(rows, sizeof(VTermLineInfo)));
        for (int y = 0; y < rows; ++y)
            fields.lineinfos[i][y].continuation = (i ? m_other : m_main)[y].wrapped;
    }
    m_cursor = fields.pos;
    m_changed.assign(rows, true);
}

// All that is on the screen joins the history, and the end of the history comes back in the new width.
void Screen::rewrap(int cols, int rows, VTermPos& cursor) {
    int last = m_rows - 1;
    while (last > cursor.row && !m_main[last].length(false))
        --last;
    const bool   full  = last == m_rows - 1;
    const qint64 first = m_history.end() - (m_main[0].wrapped && m_history.end() > m_history.first());
    Place        at;
    for (int y = 0; y <= last; ++y) {
        const bool goesOn = m_main[y].wrapped && m_history.end() > m_history.first();
        const int  before = goesOn ? m_history.cells(m_history.end() - 1) : 0;
        keep(m_main[y], y < last && m_main[y + 1].wrapped);
        if (y == cursor.row)
            at = {m_history.end() - 1, before + cursor.col};
    }
    m_history.setWidth(cols);
    qint64 under = 0;            // rows below the cursor may not push it off the screen: the lowest go
    for (qint64 line = at.line + 1; line < m_history.end(); ++line)
        under += m_history.rowsOf(line);
    for (; under >= rows; m_history.pop())
        under -= m_history.rowsOf(m_history.end() - 1);

    qint64 own = 0;
    for (qint64 line = std::max(first, m_history.first()); line < m_history.end() && own < rows; ++line)
        own += std::max(1, m_history.rowsOf(line));
    const int want = full ? rows : int(std::min<qint64>(rows, own));
    std::vector<Row> back;       // the lowest first
    while (int(back.size()) < want && m_history.end() > m_history.first()) {
        const qint64 id     = m_history.end() - 1;
        const bool   hidden = m_history.hidden(id);
        const Cells  line   = m_history.pop();
        const auto   from   = breaks(line, cols);
        int          part   = int(from.size()) - 1;
        if (id == at.line) {     // where the cursor is now
            int in = part;
            while (from[in] > at.cell)
                --in;
            cursor = {int(back.size()) + part - in, std::min(at.cell - from[in], cols - 1)}; // from below
        }
        for (; part >= 0 && int(back.size()) < want; --part) {
            Row row{Cells(line.begin() + from[part], part + 1 < int(from.size()) ? line.begin() + from[part + 1] : line.end()), 0, part > 0, hidden};
            row.used = int(row.cells.size());
            row.cells.resize(cols);
            back.push_back(std::move(row));
        }
        if (part >= 0)
            m_history.push(line.data(), from[part + 1], false, hidden);
    }
    cursor.row = std::max(0, int(back.size()) - 1 - cursor.row);
    m_main.assign(back.rbegin(), back.rend());
    m_main.resize(rows, Row{Cells(cols)});
}
