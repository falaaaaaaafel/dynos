#include "History.hpp"

#include <algorithm>

static void put(std::vector<uint8_t>& out, uint32_t v) {
    for (; v > 127; v >>= 7)
        out.push_back(uint8_t(v | 128));
    out.push_back(uint8_t(v));
}

static uint32_t get(const uint8_t*& p) {
    uint32_t v = 0;
    for (int shift = 0;; shift += 7) {
        const uint8_t b = *p++;
        v |= uint32_t(b & 127) << shift;
        if (b < 128)
            return v;
    }
}

std::vector<int> breaks(const Cells& line, int cols) {
    std::vector<int> out{0};
    const int        n = int(line.size());
    for (int at = cols; at < n; at += cols) {
        if (cols > 1 && line[at].rune == Rune::TAIL)
            --at;
        out.push_back(at);
    }
    return out;
}

int History::tall(const Line& line, const Page& page) const {
    if (line.hidden)
        return 0;
    if (line.cells <= m_cols)
        return 1;
    if (!line.wide)
        return (line.cells + m_cols - 1) / m_cols;
    Cells cells;
    unpack(page, line, cells);
    return int(breaks(cells, m_cols).size());
}

void History::push(const Cell* cells, int count, bool goesOn, bool hidden) {
    if (!goesOn || !m_count || m_pages.back().lines.back().cells + count > LONGEST) {
        if (m_pages.empty() || m_pages.back().lines.size() == PAGE) {
            if (!m_pages.empty())
                m_pages.back().packed.shrink_to_fit();
            m_pages.emplace_back();
            m_pages.back().lines.reserve(PAGE);
        }
        m_pages.back().lines.push_back({uint32_t(m_pages.back().packed.size()), 0, false, hidden});
        ++m_count;
    } else {
        const int old = tall(m_pages.back().lines.back(), m_pages.back());
        m_pages.back().rows -= old;
        m_rows -= old;
    }
    Page&        page = m_pages.back();
    Line&        line = page.lines.back();
    const size_t old  = page.packed.size();
    for (int i = 0; i < count;) {
        const Paint& s = cells[i].style;
        int          j = i + 1;
        while (j < count && cells[j].style == s)
            ++j;
        const uint32_t parts[] = {s.fg, s.bg, s.line, s.flags, s.link};
        uint8_t        which   = 0;
        for (int k = 0; k < 5; ++k)
            which |= parts[k] ? 1 << k : 0;
        page.packed.push_back(which);
        for (const uint32_t part : parts)
            if (part)
                put(page.packed, part);
        put(page.packed, uint32_t(j - i));
        for (; i < j; ++i) {
            line.wide |= cells[i].rune == Rune::TAIL;
            put(page.packed, cells[i].rune);
        }
    }
    line.cells += count;
    m_bytes += page.packed.size() - old;
    const int now = tall(line, page);
    page.rows += now;
    m_rows += now;
    trim();
}

void History::trim() {
    while (m_pages.size() > 1 && (m_count > m_most + PAGE || m_bytes > m_mostBytes)) {
        const Page& old = m_pages.front();
        m_first += qint64(old.lines.size());
        m_count -= qint64(old.lines.size());
        m_rows -= old.rows;
        m_bytes -= old.packed.size();
        m_pages.pop_front();
    }
}

void History::unpack(const Page& page, const Line& line, Cells& out) const {
    out.clear();
    out.reserve(line.cells);
    const uint8_t* p = page.packed.data() + line.from;
    while (int(out.size()) < line.cells) {
        const uint8_t which = *p++;
        Cell          cell;
        uint32_t*     parts[] = {&cell.style.fg, &cell.style.bg, &cell.style.line, &cell.style.flags, &cell.style.link};
        for (int k = 0; k < 5; ++k)
            if (which & 1 << k)
                *parts[k] = get(p);
        for (uint32_t n = get(p); n; --n) {
            cell.rune = get(p);
            out.push_back(cell);
        }
    }
}

void History::read(qint64 line, Cells& out) const {
    unpack(pageOf(line), at(line), out);
}

Cells History::pop() {
    Cells       out;
    Page&       page = m_pages.back();
    const Line  line = page.lines.back();
    unpack(page, line, out);
    const int   rows = tall(line, page);
    page.rows -= rows;
    m_rows -= rows;
    m_bytes -= page.packed.size() - line.from;
    page.packed.resize(line.from);
    page.lines.pop_back();
    --m_count;
    if (page.lines.empty())
        m_pages.pop_back();
    return out;
}

void History::clear(bool lastGoesOn) {
    m_first += m_count - (lastGoesOn && m_count);
    m_count = m_rows = 0;
    m_bytes = 0;
    m_pages.clear();
}

void History::setWidth(int cols) {
    if (cols == m_cols)
        return;
    m_cols = cols;
    m_rows = 0;
    for (Page& page : m_pages) {
        page.rows = 0;
        for (const Line& line : page.lines)
            page.rows += tall(line, page);
        m_rows += page.rows;
    }
}

void History::hide(qint64 line, bool on) {
    Page& page = m_pages[place(line) / PAGE];
    Line& it   = page.lines[place(line) % PAGE];
    const int old = tall(it, page);
    it.hidden     = on;
    const int now = tall(it, page);
    page.rows += now - old;
    m_rows += now - old;
}

qint64 History::rowOf(qint64 line) const {
    const size_t at  = place(std::clamp(line, m_first, end()));
    qint64       row = 0;
    for (size_t p = 0; p < at / PAGE; ++p)
        row += m_pages[p].rows;
    if (at / PAGE < m_pages.size())
        for (size_t i = 0; i < at % PAGE; ++i)
            row += tall(m_pages[at / PAGE].lines[i], m_pages[at / PAGE]);
    return row;
}

qint64 History::lineAt(qint64 row, int& within) const {
    qint64 line = m_first;
    for (const Page& page : m_pages) {
        if (row < page.rows) {
            for (const Line& it : page.lines) {
                const int n = tall(it, page);
                if (row < n) {
                    within = int(row);
                    return line;
                }
                row -= n;
                ++line;
            }
        }
        row -= page.rows;
        line += qint64(page.lines.size());
    }
    within = 0;
    return end();
}

size_t History::bytes() const {
    size_t n = 0;
    for (const Page& page : m_pages)
        n += page.packed.capacity() + page.lines.capacity() * sizeof(Line) + sizeof(Page);
    return n;
}
