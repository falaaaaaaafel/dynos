// Marks as PDF: Qt draws them with real lines and real letters, one page for each, and the binder takes these pages into the file.
#pragma once
#include "Draw.hpp"
#include "Words.hpp"

#include <QByteArray>
#include <QList>
#include <QRectF>
#include <string>
#include <vector>

namespace Plate {
    struct Cell {
        QRectF area;                                           // of the page, whole points wide and high
        bool   multiply = false;                               // what is below shines through
    };
    struct Set { QByteArray pdf; QList<Cell> cells; };         // one page for each cell

    using Below = std::function<QImage(const QRectF&, double)>;
    Set each(const QList<Mark>& marks, const QRectF& page, const Below& below); // one for each mark
    Set together(const QList<Mark>& marks, const QRectF& page, const Below& below); // as few as possible, all of the size of the page
    bool shines(const Mark& m);

    // Words that are there but not seen: for searching and copying. Fonts of 256 letters each, whose letters are empty.
    struct Hidden {
        std::string content;                                   // with y upwards from the lower left corner of the page
        struct Font { std::string map; int letters; };         // its table from codes to letters
        std::vector<Font> fonts;                               // named /PrismT0, /PrismT1, ...
    };
    Hidden hidden(const Words& words, double pageHeight);
}
