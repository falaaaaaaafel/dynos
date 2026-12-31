// Colours as numbers: what a screen is told (sRGB), what light really adds up to (linear), what an eye sees (CIE 1931 XYZ, OKLCH),
// and where in the spectrum a colour has its place.
#pragma once
#include <QColor>
#include <QPointF>
#include <QVariantMap>
#include <array>

namespace Colour {
    using Three  = std::array<double, 3>;
    using Matrix = std::array<Three, 3>;

    double linear(double encoded);                             // sRGB, IEC 61966-2-1, 0..1
    double encoded(double linear);
    double light(const QColor& c);                             // relative luminance Y, 0..1
    double contrast(const QColor& a, const QColor& b);         // WCAG: (light + 0.05) / (dark + 0.05), 1..21

    Three  xyz(const QColor& c);                               // of sRGB's white D65: 0.95047, 1, 1.08883
    QColor fromXyz(const Three& xyz);                          // what a screen cannot show is moved towards grey

    struct Lch { double l = 0, c = 0, h = 0; };                // OKLCH (B. Ottosson 2020), h in degrees
    Three  oklab(const QColor& c);
    Lch    oklch(const QColor& c);

    // Dominant wavelength: the line from white through the colour meets the edge of all colours at a pure one. Purples have none;
    // there it is the wavelength of their opposite.
    struct Spectral {
        double wavelength = 0;                                 // nm; 0 for greys
        double purity     = 0;                                 // 0: white, 1: as pure as light of one wavelength
        bool   opposite   = false;
    };
    Spectral spectral(const QColor& c);
    Three    observer(double nm);                              // CIE 1931, 2 degrees
    QColor   ofWavelength(double nm);                          // as near as a screen comes to it

    // White balance: what is lit by a lamp of `kelvin` looks as if by daylight. tint: -1 greener, 1 redder. In linear sRGB (Bradford).
    Matrix   balance(double kelvin, double tint);
    Three    times(const Matrix& m, const Three& v);

    QVariantMap words(const QColor& c);                        // every way to write it, for people
}
