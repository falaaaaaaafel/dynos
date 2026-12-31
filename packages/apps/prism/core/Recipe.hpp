// How a picture came to be what it is: the original and the steps from there. The original's pixels are never touched, so undo,
// "revert", and doing the same to a hundred other pictures are all only a matter of this list.
#pragma once
#include <QImage>
#include <QJsonArray>
#include <QList>
#include <QPainterPath>
#include <QTransform>
#include <QVariantMap>
#include <functional>

struct Step {
    // turn {quarters}, mirror {upsideDown}, take {corners: [x, y, ...], width, height}, scale {width, height, dpi}, light {see Develop::Light},
    // blur {shape, radius}, pixelate {shape, size}, invert, erase {shape | seed, tolerance, joined, opposite}, ground {tolerance}, cut {shape...}, resolution {dpi}
    QString     what;
    QVariantMap how;
    bool        operator==(const Step& o) const { return what == o.what && how == o.how; }
};

class Recipe {
  public:
    QList<Step> steps;
    bool        empty() const { return steps.isEmpty(); }
    bool        operator==(const Recipe& o) const { return steps == o.steps; }
    void        add(const Step& s);                            // the same sliders again, or a turn after a turn, become one step
    QByteArray  key() const;                                   // two recipes with the same key make the same picture
    QString     title() const;                                 // of the last step, for the Edit menu

    QImage     run(const QImage& original, const std::function<bool()>& stop = {}) const;
    static QImage     run(const QImage& image, const Step& s, const std::function<bool()>& stop = {});
    static Step       at(Step s, double scale);                // the same step for a smaller copy of the picture
    double            dpi() const;                             // what the steps say about it, else 0
    static QSizeF     size(const QSizeF& was, const Step& s);  // without looking at the pixels
    QSizeF            size(const QSizeF& original) const;
    static QTransform way(const QSizeF& was, const Step& s);   // where a point goes, for what is drawn on it
    static QPainterPath shape(const QVariantMap& how, const QSizeF& size); // rect, oval, lasso: { kind, points } with 0..1 across the picture
    static QImage     mask(const QImage& image, const QVariantMap& how);

    QJsonArray    json() const;
    static Recipe read(const QJsonArray& a);
};
