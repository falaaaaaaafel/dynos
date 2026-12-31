// What ffmpeg has to do so that a film comes out as it is wished: a plan of steps, with what it will cost. Nothing is run
// here. Every step works in a folder of its own beside the target; only the finished file is moved to its place.
#pragma once
#include "Facts.hpp"
#include "Film.hpp"
#include <QHash>
#include <QImage>
#include <functional>
#include <memory>

struct Wish {
    QString kind  = "film";                                    // film, sound, moving, frame, frames, sheet
    QString to    = "mp4";                                     // the ending
    QString codec = "h264";                                    // h264, hevc, vp9, av1; copy: nothing is encoded again
    int     high  = 0;                                         // the shorter side of the picture at most; 0: as it is
    double  rate  = 0;                                         // pictures per second; 0: as it is
    int     quality   = 70;                                    // 1 … 100
    double  megabytes = 0;                                     // as large as this; 0: as the quality needs
    bool    sound     = true;
    int     voice     = 0;                                     // which audio track
    QString words;                                             // "", soft, burnt
    QString wordsFrom;                                         // a file, or the number of a track
    double  from = 0, to_ = 0;                                 // only this part of the film; 0, 0: all
    double  every = 1;                                         // frames: seconds between two
    int     across = 4, down = 5;                              // sheet
    bool    hardware = false;                                  // the graphics processor encodes
    bool    render   = false;                                  // dynos-render is there: it finds the fastest way and measures the quality
    static Wish fromMap(const QVariantMap& m);
};

struct Step {
    Call    call;                                              // empty program: `deed` does it
    QString says;                                              // "Encoding", …
    double  length = 0;                                        // seconds of film that come out, for the progress
    double  weight = 1;                                        // how much of all the work it is
    std::function<QString(const QString& folder)> deed;        // gives what went wrong
};
struct Plan {
    QList<Step> steps;
    QString     result;                                        // the file in the working folder; for "frames" a folder
    QString     how;                                           // what happens, in words
    QString     trouble;                                       // it cannot be done, and why
    double      bytes = 0, seconds = 0;                        // about
    double      limit = 0;                                     // bytes it may not be larger than
    double      videoBits = 0;                                 // what was asked of the encoder, if there is a limit
    std::shared_ptr<Plan> instead;                             // done if this one fails: slower, but it always works
};
// A film that is cut without being encoded: only the pictures between a cut and the next one that stands by itself are.
struct Cuts {
    struct Part {
        QString source;
        double  from = 0, to = 0;                              // source time, on whole pictures
        bool    copy = false;
        double  stop = -1;                                     // copy: up to the picture that is read at this time; −1: to the end
        int     piece = 0;
    };
    QList<Part> parts;
    Film        film;                                          // the same, with its cuts on whole pictures
    double      again = 0;                                     // seconds that are encoded
    double      still = 0.01;                                  // less than the time between two pictures
    QString     why;                                           // it cannot be done so, and why
};

namespace Bake {
    using Known = QHash<QString, Facts>;

    // Why the film must be encoded again; empty if its data can be copied as it is.
    QString whyExact(const Film& film, const Known& known, const QString& to);
    // The same film with every cut on the nearest key frame. `moved`: by how much at most.
    Film    onKeys(const Film& film, const QHash<QString, QList<double>>& keys, double* moved = nullptr);
    Plan    plan(const Film& film, const Known& known, const Wish& wish, double speed = 1); // speed: of this computer, measured (see cost)
    using Marks = QHash<QString, QList<Mark>>;                 // of every file, around its cuts
    Cuts    cuts(const Film& film, const Known& known, const Marks& marks, const QString& to);
    // Copies all that can be copied, encodes the rest, compares what came out with the source, and does `whole` if it differs.
    Plan    smart(const Cuts& cuts, const Known& known, const Wish& whole, double speed = 1);
    Plan    join(const QStringList& parts, const QString& to, bool picture); // what was recorded in pieces, as one file

    QSize   sizeOf(const Film& film, const Known& known, int high); // of what comes out, in whole pairs of pixels
    double  cost(const QString& codec, bool hardware);         // pixels per second that a computer like this encodes
    double  bitsFor(const QSize& size, double rate, const QString& codec, int quality, bool hardware); // about, for a film like most
    QString container(const QString& path);                    // the ending that a copy of this file gets

    QImage  paint(const Title& title, const QSize& size);      // as large as the picture; the same for the preview and the file
    QImage  sheet(const QList<QImage>& pictures, const QList<double>& times, int across, const QString& title, const QString& facts);

    // Subtitles in SubRip form, moved to where their words are in the edited film.
    QByteArray words(const QByteArray& srt, const Film& film, const QString& source);

    // The parameters of H.264 in front of a picture, and a film (MP4) whose head gets all of them: see smart.
    QList<QByteArray> parameters(const QByteArray& h264);
    QByteArray        head(const QList<QByteArray>& parameters); // avcC; empty: two of them contradict each other
    QString           behead(const QString& film, const QByteArray& avcC); // what went wrong

    Call    tryHardware(const QString& codec, bool frugal = false); // fails where the graphics processor cannot do it. Frugal: its
                                                               // encoder alone, without the part of it that draws
    double  heard(const QByteArray& line);                     // seconds of film that are done, from ffmpeg's progress; −1: another line
}
