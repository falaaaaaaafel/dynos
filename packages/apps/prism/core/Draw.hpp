// Draws marks. The window, the thumbnails, the printer and the saved file all use this one, so all look the same.
#pragma once
#include "Mark.hpp"

#include <QPainter>
#include <functional>

namespace Draw {
    struct Scene {
        QRectF page;                                           // what a spotlight darkens
        // The page itself under a mark, without marks: `area` of it with `scale` pixels to a unit. For the loupe.
        std::function<QImage(const QRectF& area, double scale)> below = {};
        double scale = 1;                                      // pixels to a unit where it is painted
        bool   file  = false;                                  // onto paper or into a file: what is only a hint in the window is left out
    };
    void one(QPainter& p, const Mark& m, const Scene& scene);
    // In their order; the spotlights of a page are one darkness with several holes.
    void all(QPainter& p, const QList<Mark>& marks, const Scene& scene);
    void spots(QPainter& p, const QList<Mark>& marks, const Scene& scene);

    QPainterPath outline(const Mark& m);                       // of a shape, in the page, turned
    QSizeF       wordSize(const Mark& m, double wide);         // how much room its words take; wide: 0 for as wide as they like
    QFont        fontOf(const Mark& m);                        // 100 units high; what is painted with it is scaled by size/100
    Mark         fitted(Mark m);                               // a box around words grows with them
    double       room(const Mark& m);                          // between the words and the edge of their box

    struct Tool { QString id, title, words; QColor colour; };  // stamps and ticks there are
    QList<Tool>  stamps();
    QList<Tool>  ticks();
}
