// Picture files: read with their right side up, written in every format that this computer knows.
#pragma once
#include <QByteArray>
#include <QImage>
#include <QList>
#include <QString>

namespace Picture {
    struct Info {
        QString format;                                        // "jpeg"; empty: not a picture
        QSize   size;                                          // the right way up
        int     frames  = 1;
        bool    moving  = false;
        bool    vector  = false;
        bool    clear   = false;                               // may be see-through
        bool    plain   = false;                               // a JPEG that can go into a PDF as it is: RGB, and the right way up
        int     depth   = 8;
        double  dpi     = 0;                                   // 0: it does not say
        QString profile;
    };
    struct Frame { QImage image; int ms = 0; };

    Info   look(const QByteArray& bytes, const QString& name); // without reading the pixels
    Info   look(const QString& path);                          // and here not even the file
    QImage read(const QByteArray& bytes, const QString& name, Info* info = nullptr, int frame = 0, const QSize& most = {}, bool deep = false); // in sRGB; empty: `why` in Info::format is not set
    QImage lines(const QByteArray& bytes, const QRect& part);  // a part of a JPEG that is `plain`, as read() has it: what is above is unpacked and thrown away
    QList<Frame> frames(const QByteArray& bytes, int most = 2000, qint64 bytesMost = 256 << 20);

    struct Format { QString id, name, ending; bool quality, clear; };
    QList<Format> formats();                                   // to save in, the common ones first
    QByteArray    write(const QImage& image, const QString& format, int quality, const QByteArray& exif = {}); // empty: it did not work
    bool          isPicture(const QString& path);              // by its name
    QStringList   endings();
}
