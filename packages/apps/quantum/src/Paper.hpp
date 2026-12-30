// The text as it is seen: what has scrolled away with the screen below it, as one roll of rows. Rows that are folded
// away do not count. It only reads, and is made anew whenever it is needed.
#pragma once
#include "Screen.hpp"
#include <functional>

// A line as a string, and which cell each letter of it stands in.
struct Reading {
    QString          text;
    std::vector<int> cell;               // one more than there are letters: the end
    int              letter(int cell) const; // the letter that stands there
};

class Paper {
  public:
    explicit Paper(const Screen& screen);

    qint64 rows() const { return m_above + qint64(m_shown.size()); }
    qint64 above() const { return m_above; }              // rows before those of the screen
    int    onScreen(qint64 row) const;                    // its row of the screen, or -1
    qint64 ofScreen(int row) const;                       // the other way

    // `each` gets the number of the row, its place, and its cells.
    void   read(qint64 from, int count, const std::function<void(int, Place, const Cell*, int)>& each) const;
    Place  at(qint64 row, int col) const;
    qint64 rowOf(Place place, int* col = nullptr) const;

    qint64 first() const { return m_alternate ? 0 : m_screen.history().first(); }
    qint64 end() const { return m_places.back().line; }
    Cells  line(qint64 id) const;
    bool   hidden(qint64 id) const;                       // folded away
    Reading reading(qint64 id) const;
    QString text(Place from, Place to) const;             // without `to`
    QString html(Place from, Place to, const Palette& palette) const;

  private:
    const Screen&      m_screen;
    bool               m_alternate;
    std::vector<Place> m_places;                          // of each row of the screen
    std::vector<int>   m_shown;                           // the rows of the screen that are not folded
    qint64             m_above;
};

QRgb ink(uint32_t colour, QRgb otherwise, const Palette& palette);
