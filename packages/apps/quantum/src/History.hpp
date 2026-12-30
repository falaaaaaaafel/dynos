// The lines that have left the screen. They are kept as lines, not as rows: another width of the window changes where
// they break and nothing else. A line is packed into runs of one style, about a byte for each letter.
#pragma once
#include "Cells.hpp"
#include <deque>

class History {
  public:
    static constexpr int PAGE = 256;            // lines
    static constexpr int LONGEST = 1 << 16;     // cells of one line; what is longer goes on in the next

    explicit History(int lines = 100000, size_t bytes = 64 << 20) : m_most(lines), m_mostBytes(bytes) {}

    void   push(const Cell* cells, int count, bool goesOn, bool hidden); // goesOn: it belongs to the last line
    Cells  pop();                               // takes the last line back
    void   clear(bool lastGoesOn);              // lastGoesOn: the end of the last line is still on the screen
    void   setWidth(int cols);

    qint64 first() const { return m_first; }    // the lines are first() … end() - 1
    qint64 end() const { return m_first + m_count; }
    int    cells(qint64 line) const { return at(line).cells; }
    bool   hidden(qint64 line) const { return at(line).hidden; }
    void   hide(qint64 line, bool on);
    void   read(qint64 line, Cells& out) const;

    qint64 rows() const { return m_rows; }      // at this width, without the hidden ones
    qint64 rowOf(qint64 line) const;
    qint64 lineAt(qint64 row, int& within) const; // within: which row of that line
    int    rowsOf(qint64 line) const { return tall(at(line), pageOf(line)); }
    size_t bytes() const;

  private:
    struct Line {
        uint32_t from = 0;                      // in the page
        int      cells = 0;
        bool     wide = false, hidden = false;  // wide: has a letter of two cells
    };
    struct Page {
        std::vector<uint8_t> packed;
        std::vector<Line>    lines;
        qint64               rows = 0;
    };
    size_t      place(qint64 line) const { return size_t(line - m_first); }
    const Page& pageOf(qint64 line) const { return m_pages[place(line) / PAGE]; }
    const Line& at(qint64 line) const { return pageOf(line).lines[place(line) % PAGE]; }
    int         tall(const Line& line, const Page& page) const;
    void        unpack(const Page& page, const Line& line, Cells& out) const;
    void        trim();

    std::deque<Page> m_pages;                   // all but the last are full
    qint64           m_first = 0, m_count = 0, m_rows = 0;
    int              m_cols = 80, m_most;
    size_t           m_mostBytes, m_bytes = 0;
};

// Where each row of a line begins. A wide letter that does not fit any more goes to the next row.
std::vector<int> breaks(const Cells& line, int cols);
