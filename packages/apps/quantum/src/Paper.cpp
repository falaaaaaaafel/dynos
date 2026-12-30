#include "Paper.hpp"

#include <algorithm>

Paper::Paper(const Screen& screen)
    : m_screen(screen), m_alternate(screen.alternate()), m_places(screen.places()), m_above(m_alternate ? 0 : screen.history().rows()) {
    for (int y = 0; y < screen.rows(); ++y)
        if (!screen.row(y).hidden)
            m_shown.push_back(y);
}

int Paper::onScreen(qint64 row) const {
    row -= m_above;
    return row >= 0 && row < qint64(m_shown.size()) ? m_shown[row] : -1;
}

qint64 Paper::ofScreen(int row) const {
    return m_above + (std::lower_bound(m_shown.begin(), m_shown.end(), row) - m_shown.begin());
}

void Paper::read(qint64 from, int count, const std::function<void(int, Place, const Cell*, int)>& each) const {
    const History& past = m_screen.history();
    int            done = 0;
    if (from < m_above) {
        int    within;
        Cells  cells;
        for (qint64 line = past.lineAt(from, within); done < count && line < past.end(); ++line, within = 0) {
            if (past.hidden(line))
                continue;
            past.read(line, cells);
            const auto starts = breaks(cells, m_screen.cols());
            for (; within < int(starts.size()) && done < count; ++within, ++done) {
                const int stop = within + 1 < int(starts.size()) ? starts[within + 1] : int(cells.size());
                each(done, {line, starts[within]}, cells.data() + starts[within], stop - starts[within]);
            }
        }
    }
    for (; done < count; ++done) {
        const int y = onScreen(from + done);
        if (y < 0)
            return;
        each(done, m_places[y], m_screen.row(y).cells.data(), m_screen.cols());
    }
}

Place Paper::at(qint64 row, int col) const {
    row = std::clamp<qint64>(row, 0, rows() - 1);
    col = std::max(col, 0);
    Place out;
    read(row, 1, [&](int, Place from, const Cell*, int) { out = {from.line, from.cell + col}; });
    return out;
}

qint64 Paper::rowOf(Place place, int* col) const {
    const auto after = std::upper_bound(m_places.begin(), m_places.end() - 1, place);
    if (after != m_places.begin()) {
        if (col)
            *col = place.cell - (after - 1)->cell;
        return ofScreen(int(after - 1 - m_places.begin()));
    }
    const History& past = m_screen.history();
    if (place.line < past.first() || past.hidden(place.line)) {
        if (col)
            *col = 0;
        return past.rowOf(place.line);
    }
    Cells cells;
    past.read(place.line, cells);
    const auto starts = breaks(cells, m_screen.cols());
    const auto row    = std::upper_bound(starts.begin(), starts.end(), place.cell) - starts.begin() - 1;
    if (col)
        *col = place.cell - starts[row];
    return past.rowOf(place.line) + row;
}

bool Paper::hidden(qint64 id) const {
    if (m_alternate || id < m_screen.history().end())
        return !m_alternate && id >= m_screen.history().first() && m_screen.history().hidden(id);
    for (int y = 0; y < m_screen.rows(); ++y)
        if (m_places[y].line == id)
            return m_screen.row(y).hidden;
    return false;
}

Cells Paper::line(qint64 id) const {
    Cells out;
    if (!m_alternate && id >= m_screen.history().first() && id < m_screen.history().end())
        m_screen.history().read(id, out);
    for (int y = 0; y < m_screen.rows(); ++y)
        if (m_places[y].line == id) {
            const Row& row = m_screen.row(y);
            const int  n   = row.length(m_places[y + 1].line == id);
            out.insert(out.end(), row.cells.begin(), row.cells.begin() + n);
        }
    return out;
}

int Reading::letter(int at) const {
    const auto last = std::upper_bound(cell.begin(), cell.end() - 1, at); // the right half of a wide letter is that letter
    return last == cell.begin() ? 0 : int(std::lower_bound(cell.begin(), last, last[-1]) - cell.begin());
}

static Reading readingOf(const Cells& cells) {
    Reading out;
    out.text.reserve(cells.size());
    out.cell.reserve(cells.size() + 1);
    for (int i = 0; i < int(cells.size()); ++i) {
        const char32_t rune = cells[i].rune;
        if (rune == Rune::TAIL)
            continue;
        if (rune < 0x10000)
            out.text += rune == Rune::EMPTY ? u' ' : QChar(char16_t(rune));
        else
            out.text += Rune::text(rune);
        out.cell.resize(out.text.size(), i);
    }
    out.cell.push_back(int(cells.size()));
    return out;
}

Reading Paper::reading(qint64 id) const { return readingOf(line(id)); }

QString Paper::text(Place from, Place to) const {
    QString out;
    for (qint64 id = std::max(from.line, first()); id <= to.line && id < end(); ++id) {
        const Reading r     = reading(id);
        const int     begin = id == from.line ? r.letter(from.cell) : 0;
        const int     stop  = id == to.line ? int(std::lower_bound(r.cell.begin(), r.cell.end() - 1, to.cell) - r.cell.begin()) : int(r.text.size());
        if (id == from.line && from.cell >= r.cell.back())
            ;                              // past the end of the line
        else
            out += QStringView(r.text).sliced(begin, std::max(0, stop - begin));
        if (id < to.line)
            out += u'\n';
    }
    return out;
}

QRgb ink(uint32_t colour, QRgb otherwise, const Palette& palette) {
    return !colour ? otherwise : colour & Ink::TRUE ? 0xff000000 | (colour & 0xffffff) : palette.named[colour & 255];
}

QString Paper::html(Place from, Place to, const Palette& palette) const {
    const auto name = [](QRgb c) { return QString("#%1").arg(c & 0xffffff, 6, 16, QChar('0')); };
    QString    out  = "<pre style=\"font-family:monospace;color:" + name(palette.text) + ";background:" + name(palette.ground) + "\">";
    for (qint64 id = std::max(from.line, first()); id <= to.line && id < end(); ++id) {
        const Cells cells = line(id);
        int         i     = id == from.line ? from.cell : 0;
        const int   stop  = id == to.line ? std::min(to.cell, int(cells.size())) : int(cells.size());
        while (i < stop) {
            const Paint s = cells[i].style;
            const int   j = i;
            while (i < stop && cells[i].style == s)
                ++i;
            QRgb text = ink(s.fg, palette.text, palette), ground = ink(s.bg, palette.ground, palette);
            if (s.has(Paint::Inverse))
                std::swap(text, ground);
            QString css = "color:" + name(text);
            if (ground != palette.ground) css += ";background:" + name(ground);
            if (s.has(Paint::Bold)) css += ";font-weight:bold";
            if (s.has(Paint::Italic)) css += ";font-style:italic";
            if (s.under() || s.has(Paint::Strike)) css += QString(";text-decoration:") + (s.under() ? "underline " : "") + (s.has(Paint::Strike) ? "line-through" : "");
            out += "<span style=\"" + css + "\">" + readingOf(Cells(cells.begin() + j, cells.begin() + i)).text.toHtmlEscaped() + "</span>";
        }
        if (id < to.line)
            out += '\n';
    }
    return out + "</pre>";
}
