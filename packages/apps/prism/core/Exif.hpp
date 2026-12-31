// What a camera wrote into a picture: read, carried over when the picture is saved again, or taken out without touching a pixel.
// Knows JPEG, PNG, WebP, TIFF and the boxes of HEIC, AVIF and JPEG XL. Files are not to be trusted: every length is checked.
#pragma once
#include <QByteArray>
#include <QList>
#include <QString>

namespace Exif {
    struct Fact { QString group, name, value; };               // group: "camera", "picture", "place"
    struct Told {
        QList<Fact> facts;
        int         orientation = 1;
        bool        placed      = false;
        double      latitude = 0, longitude = 0, altitude = 0; // degrees, metres
        bool        hasMore     = false;                       // something is written there, whether we can read it or not
    };
    struct Part { qsizetype from = -1, size = 0; bool there() const { return from >= 0; } };

    Part       find(const QByteArray& file);                   // the TIFF block of the Exif data
    Told       read(const QByteArray& file);
    Told       readBlock(const QByteArray& tiff);
    QByteArray block(const QByteArray& file);

    // Without anything but the picture, or only without the place. Empty if this kind of file cannot be changed without encoding it again.
    QByteArray without(const QByteArray& file, bool onlyPlace);
    // Into a freshly written JPEG, PNG or WebP, upright and without the small old picture in it.
    QByteArray with(const QByteArray& file, QByteArray tiff, int width, int height);
    QByteArray clean(QByteArray tiff, bool place);             // orientation 1, no thumbnail; place: false takes it out
    // A JPEG whose pixels stay as they are, but which is held another way (1 to 8) from now on. `all`: it keeps telling what the camera wrote.
    QByteArray held(const QByteArray& jpeg, int orientation, int width, int height, bool place, bool all);
    QString    coordinates(double latitude, double longitude); // 52°31'12.0" N, 13°24'18.0" E
}
