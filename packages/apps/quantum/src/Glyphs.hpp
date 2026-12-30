// The pictures of all letters that were needed so far, for one font in one size. Each is drawn once. A picture has the
// size of a cell; a wide letter has two.
#pragma once
#include "Cells.hpp"
#include <QFont>
#include <QHash>
#include <QImage>
#include <memory>

class Glyphs {
  public:
    struct Picture {
        uint32_t tile  = 0;             // its place; the right half of a wide one is the next
        bool     colour = false;        // in the other sheet, with colours of its own
    };
    static constexpr int WIDTH = 2048;  // of a sheet, in pixels

    // The same font in the same size is shared by all panes. `pixels` is the size on the screen: 13 at scale 2 is 26.
    // `spacing` is the distance of the lines, 1 as the font has it.
    static std::shared_ptr<Glyphs> of(const QString& family, qreal pixels, qreal spacing);
    static QString                 family(const QString& wanted); // or what stands in for it

    Glyphs(const QString& family, qreal pixels, qreal spacing);
    int     round() const { return m_round; }                     // another one: the sheets were full and began again
    void    makeRoom();                                           // before a page is made: never while one is
    Picture of(char32_t rune, bool bold, bool italic, int cells);

    QSize   cell() const { return m_cell; }
    int     baseline() const { return m_baseline; }
    int     line() const { return m_line; }                       // thickness
    int     tiles(bool colour) const { return colour ? m_colours.count : m_masks.count; }
    int     perRow() const { return WIDTH / m_cell.width(); }
    const QImage& sheet(bool colour) const { return colour ? m_colours.image : m_masks.image; }

  private:
    struct Sheet {
        QImage image;
        int    count = 0;
    };
    QImage  draw(char32_t rune, bool bold, bool italic, int cells) const;
    Picture add(const QImage& picture, int cells);

    void    empty();

    QFont                   m_font;
    QSize                   m_cell;
    int                     m_baseline, m_line, m_round = 0;
    Sheet                   m_masks, m_colours;
    QHash<quint64, Picture> m_known;
    Picture                 m_quick[4][128];                      // ASCII, without asking the table
};
