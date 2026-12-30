// Colour as light: what a picture is made of, calculated from its pixels, and where its black bars are.
//
// Luma and colour difference after ITU-R BT.709: Y' = 0.2126 R' + 0.7152 G' + 0.0722 B', Cb = (B' − Y') / 1.8556,
// Cr = (R' − Y') / 1.5748. How many pixels lie at a place is shown by the logarithm, as film and the eye see it.
#pragma once
#include <QImage>
#include <array>

namespace Light {
    struct Colour { double y, cb, cr; };                       // 0…1, −½…½
    Colour of(QRgb pixel);

    using Counts = std::array<std::array<quint32, 256>, 4>;    // red, green, blue, luma
    Counts histogram(const QImage& picture);

    QImage drawHistogram(const QImage& picture, const QSize& size);
    QImage drawWaveform(const QImage& picture, const QSize& size, bool parade = false); // luma over the width; or red, green and blue beside each other
    QImage drawVectors(const QImage& picture, int size);       // each colour at its angle, as far out as it is strong
    QPointF placeOf(const Colour& c, int size);                // of a colour among the vectors

    // The part of the picture without black bars, common to all of these. Empty if all is black, or no bars are there.
    QRect  within(const QList<QImage>& pictures);
}
