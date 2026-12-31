// What is drawn on a page or a picture: lines, shapes, words, signatures. Lengths are those of the page: points of a PDF, pixels of a
// picture; y goes down. A mark is a plain value: to change one is to put another in its place, so that undo is only the old list.
#pragma once
#include <QPainterPath>
#include <QColor>
#include <QDateTime>
#include <QImage>
#include <QJsonObject>
#include <QList>
#include <QPolygonF>
#include <QRectF>
#include <QString>

class QTransform;

struct Mark {
    enum Kind {
        Pen, Marker,                                           // drawn by hand; the marker is wide and lets the page through
        Highlight, Underline, Strike,                          // on words: `rects`
        Text, Note, Line, Arrow, Rect, Oval, Polygon, Star, Speech, Loupe, Spot, Stamp, Step, Tick, Sign, Picture,
        Length, Angle,                                         // measured: two points, or three
        Redact,                                                // what is below goes when the file is saved
        KINDS
    };
    quint64       id    = 0;                                   // 0: not on a page yet
    Kind          kind  = Pen;
    QPolygonF     points;                                      // pen: as drawn; line: both ends and how far its middle is off; angle: arm, corner, arm
    QList<QRectF> rects;
    QRectF        box;
    double        turn = 0;                                    // of the box, degrees clockwise
    QColor        line = QColor("#ff3b30"), fill = Qt::transparent;
    double        width = 3, opacity = 1;
    int           dash  = 0;                                   // 0: whole, 1: dashes, 2: dots
    int           ends  = 1;                                   // arrow: 1 at its end, 2 at both, 3 at its beginning
    bool          shadow = false;
    QString       text, font = QStringLiteral("Inter"), sign;  // sign: which stamp or tick
    double        size = 16;                                   // of the letters
    bool          bold = false, italic = false;
    int           align   = 0;                                 // 0: left, 1: middle, 2: right
    int           corners = 6;                                 // of a polygon or star; the number of a step
    double        power   = 2;                                 // loupe: how much larger. star: how deep, 0..1
    QPointF       tip;                                         // speech: where it points, from the middle of the box
    QImage        image;
    QString       author;
    QDateTime     when;
    quint64       group = 0;

    static QString     name(Kind k);                           // "highlight"
    static Kind        kindOf(const QString& name);            // KINDS: none of ours
    static QString     title(Kind k);                          // "Highlight"
    static bool        boxed(Kind k);                          // its place is `box`
    static bool        onWords(Kind k) { return k == Highlight || k == Underline || k == Strike; }
    static bool        wordy(Kind k) { return k == Text || k == Speech || k == Note || k == Stamp; }

    QPointF            middle() const { return bounds().center(); }
    QRectF             bounds() const;                         // without width and shadow
    QRectF             painted() const;                        // all that it touches
    bool               hit(const QPointF& p, double near, bool inside = false) const;
    QList<QPointF>     handles(double unit) const;             // where it can be taken; boxed: 0..7 from the upper left on clockwise, 8 turns it, 9 is its own
    static QString     handleShape(const Mark& m, int i);      // cursor: "size", "move", "turn"
    Mark               pulled(int handle, const QPointF& to, bool even, bool aboutMiddle) const;
    Mark               moved(const QPointF& by) const;
    Mark               mapped(const QTransform& by) const;     // page turned, picture cropped or scaled
    QPointF            bend() const;                           // where the line's middle is
    QPainterPath       spine() const;                          // of a line, arrow, pen

    QJsonObject        json() const;                           // without the image
    static Mark        read(const QJsonObject& o);             // kind KINDS if it makes no sense
};
