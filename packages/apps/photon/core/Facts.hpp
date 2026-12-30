// What a file is made of, as ffprobe tells it.
#pragma once
#include "Tool.hpp"
#include <QList>
#include <QVariant>
#include <functional>

struct Stream {
    QString kind;                                              // video, audio, subtitle
    QString codec, profile, language, title, layout;
    int     index = 0;                                         // of its kind
    int     channels = 0, sampleRate = 0;
    double  bits = 0;                                          // per second
    bool    cover = false;                                     // a picture, not a film
};
// One picture as it lies in the file, in the order in which they are read: when it is shown, when it is needed, and whether
// it stands by itself. `dts` is NaN if the file does not tell it at all.
struct Mark {
    double pts = 0, dts = 0;
    bool   key = false;
};
struct Facts {
    QString       path, format, trouble;
    double        length = 0, size = 0, bits = 0;
    double        begin = 0;                                   // what its own clock says at the start
    QList<Stream> streams;
    int           wide = 0, high = 0;                          // as it is seen: with its turn and the shape of its pixels
    int           coded[2] = {0, 0};
    double        rate = 0;                                    // pictures per second
    int           ticks = 0;                                   // the clock of its picture, in parts of a second; 0: another kind
    int           delay = 0;                                   // pictures that must be read before the first can be shown
    int           turn = 0;
    bool          interlaced = false;
    QString       pixel, transfer, primaries, matrix, range;
    QString       artist, album, name, made;

    const Stream* first(const char* kind) const;               // no cover for "video"
    int           count(const char* kind) const;
    bool          hdr() const { return transfer == "smpte2084" || transfer == "arib-std-b67"; }
    int           depth() const { return pixel.contains("12") ? 12 : pixel.contains("10") ? 10 : 8; }

    static Call   call(const QString& path);
    static Facts  parse(const QString& path, const QByteArray& json);
    static void   ask(const QString& path, QObject* whose, std::function<void(const Facts&)> then); // `then` comes later, unless `whose` is gone

    // How the pictures lie around a place. Nothing is decoded for it.
    static Call        marksNear(const QString& path, double at, double begin = 0);
    static QList<Mark> marks(const QByteArray& said, double begin = 0);
    static QList<Mark> joined(QList<Mark> all);                // in their order, each once
};
namespace Input {
    // The arguments before a file. A file may not lead ffmpeg to other places, least of all into the network.
    QStringList of(const QString& path);
}
