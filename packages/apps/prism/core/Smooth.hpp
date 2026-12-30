// From what a hand draws to a line that looks as it was meant.
#pragma once
#include <QPainterPath>
#include <QPolygonF>
#include <QRectF>
#include <QString>

namespace Smooth {
    QPolygonF    calm(const QPolygonF& drawn, double tremble); // without the tremble of the hand, and with only the points it takes
    QPainterPath curve(const QPolygonF& points);               // through all of them: centripetal Catmull-Rom, as Bezier pieces
    QPainterPath ribbon(const QPolygonF& drawn, double width); // as from a pen: thinner where it was fast. The points are as they came, evenly in time

    struct Shape {                                             // what a rough drawing was meant to be; `kind` empty: only a line
        QString   kind;                                        // "line", "rect", "oval", "polygon"
        QRectF    box;
        QPolygonF points;
    };
    Shape guess(const QPolygonF& drawn);
}
