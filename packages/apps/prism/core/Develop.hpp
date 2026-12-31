// What is done to the pixels of a picture, with eight or with sixteen bits to a part: what comes in decides. Light adds up in linear numbers, so what mixes pixels or light works there: scaling,
// turning, exposure, white balance, blur. What the eye judges, such as contrast, works on the encoded ones.
#pragma once
#include <QImage>
#include <QPainterPath>
#include <QPolygonF>
#include <QVariantMap>
#include <array>
#include <functional>
#include <vector>

namespace Develop {
    using Stop = std::function<bool()>;                        // true: not wanted any more; what comes back is empty then

    struct Light {                                             // the sliders; 0 leaves a picture as it is, -1..1 unless it says something else
        double exposure = 0;                                   // stops: 1 is twice the light, -4..4
        double contrast = 0, highlights = 0, shadows = 0;
        double black = 0, white = 1, middle = 1;               // levels: what becomes black and white, and the gamma between, 0.2..5
        double warmth = 0, tint = 0;
        double saturation = 0, sepia = 0;                      // sepia 0..1
        double sharpness = 0;                                  // 0..1
        bool   plain() const;
        QVariantMap  map() const;
        static Light read(const QVariantMap& m);
    };
    double tone(const Light& l, double encoded);               // the curve of brightness: 0..1 in and out, never falling
    // The rest of the sliders as numbers for each pixel, for the processor and for the shader of the window alike.
    struct Glass { std::array<float, 9> balance{}; float rich = 1, brown = 0, sharp = 0; };
    Glass  glass(const Light& l);
    double softness(const QSizeF& picture);                    // how wide the neighbourhood is that sharpening looks at, in pixels of the picture
    int    reach(double sigma);                                // how far it looks
    std::vector<float> edges(const QImage& image, double sigma); // -0.25..0.25
    // Sharpening comes first, then the white balance, the curve of brightness, saturation and sepia. `sigma`: for a part or a small copy of a
    // picture, what it would be there; 0: this is all of it.
    QImage lit(const QImage& image, const Light& l, const Stop& stop = {}, double sigma = 0);

    struct Histogram {
        std::array<int, 256> red{}, green{}, blue{}, light{};
    };
    Histogram count(const QImage& image);
    Light     levels(const Histogram& h);                      // automatic: a thousandth of the pixels may become black or white

    QImage scaled(const QImage& image, const QSize& to, const Stop& stop = {}); // Lanczos with three lobes, or the mean when it gets smaller
    // A part of it (which may begin between two pixels) as a picture of this size. deep: with sixteen bits, whatever it had. pixels: as squares.
    QImage window(const QImage& image, const QRectF& part, const QSize& to, bool deep = false, bool pixels = false, const Stop& stop = {});
    QImage turned(const QImage& image, int quarters);          // clockwise
    QImage mirrored(const QImage& image, bool upsideDown);
    // Four corners in the picture (upper left, clockwise) become the corners of a picture of this size: crop, straighten and perspective in one.
    QImage taken(const QImage& image, const QPolygonF& corners, const QSize& to, const Stop& stop = {});
    QPolygonF frame(const QRectF& box, double degrees);        // the corners of a box turned about its middle
    double room(const QSizeF& picture, const QSizeF& box, double degrees); // how much a box in the middle may grow, turned, before it leaves the picture
    QSize  sizeOf(const QPolygonF& corners);                   // the size that a sheet with these corners had

    QImage blurred(const QImage& image, const QPainterPath& where, double radius);
    QImage pixelated(const QImage& image, const QPainterPath& where, int size);
    QImage inverted(const QImage& image);

    // What is chosen: 255 in, 0 out. In the size of the picture.
    QImage maskOf(const QSize& size, const QPainterPath& where);
    QImage alike(const QImage& image, const QPoint& seed, double tolerance, bool joined); // all that has the colour there; joined: only what hangs together
    QImage background(const QImage& image, double tolerance);  // the plain colour that touches the edges
    QImage opposite(const QImage& mask);
    QRect  boundsOf(const QImage& mask);
    QImage erased(const QImage& image, const QImage& mask);    // see-through where it is chosen
    QImage cut(const QImage& image, const QImage& mask);       // only what is chosen, see-through around it
    QImage difference(const QImage& a, const QImage& b);

    QImage ink(const QImage& paper, const QColor& colour);     // a signature on paper: only the ink, cut out
    void   bands(int count, const std::function<void(int, int)>& work); // on all cores: work(from, to)
}
