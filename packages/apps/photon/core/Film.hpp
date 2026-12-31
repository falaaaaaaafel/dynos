// An edited film: which pieces of which files come one after the other, and what is done to them. Only numbers; the
// files are never touched. Times are seconds: `source` time is that of a file, `film` time that of what comes out.
#pragma once
#include <QList>
#include <QRectF>
#include <QString>
#include <QVariant>

struct Piece {
    QString source;
    double  from = 0, to = 0;                                  // source time
    double  speed = 1, volume = 1;                             // 0: silent
    double  fadeIn = 0, fadeOut = 0;                           // film time; picture and sound
    double  length() const { return (to - from) / speed; }
    bool    plain() const { return speed == 1 && volume == 1 && fadeIn <= 0 && fadeOut <= 0; }
    bool    operator==(const Piece&) const = default;
};
struct Title {
    QString text;
    double  from = 0, to = 0;                                  // film time
    QPointF at{0.5, 0.85};                                     // its middle, as a share of the picture
    double  size = 0.07;                                       // of the height of the picture
    QString colour = "#ffffff";
    bool    shade = true;                                      // a soft shadow, to be read on anything
    bool    operator==(const Title&) const = default;
};
struct Patch {                                                 // a part that nobody shall see
    QRectF where{0.35, 0.35, 0.3, 0.3};                        // as shares of the picture
    double from = 0, to = 0;                                   // film time
    bool   operator==(const Patch&) const = default;
};

struct Film {
    static constexpr double LEAST = 0.04;                      // no piece is shorter

    QList<Piece> pieces;
    int          turn   = 0;                                   // clockwise: 0, 90, 180, 270
    bool         mirror = false, upside = false;               // left and right, top and bottom, after the turn
    QRectF       crop{0, 0, 1, 1};                             // of the picture as it is seen, turned and mirrored; so are titles and patches
    bool         silent = false;                               // without the sound of the files
    QString      sound;                                        // a file to hear in its place
    double       soundAt = 0;                                  // where it begins there
    QList<Title> titles;
    QList<Patch> patches;
    bool         operator==(const Film&) const = default;

    struct Place { int piece = -1; double source = 0; };
    double  length() const;
    double  start(int piece) const;                            // film time
    Place   at(double film) const;                             // the last piece for its very end
    double  where(const Place& p) const;                       // back: film time
    bool    cropped() const { return crop != QRectF(0, 0, 1, 1); }
    bool    plainPicture() const { return !turn && !mirror && !upside && !cropped() && titles.isEmpty() && patches.isEmpty(); }

    // Each says whether it changed anything. What lies on the film (titles, patches) follows the picture below it.
    bool split(double film);
    bool remove(int piece);
    bool removeRange(double from, double to);
    bool keepRange(double from, double to);                    // trim to it
    bool move(int piece, int to);
    bool trim(int piece, double from, double to, double most); // source time; `most`: the length of the file
    bool insert(int at, const Piece& piece);
    bool set(int piece, const QString& what, double value);    // speed, volume, fadeIn, fadeOut
    void rotate(int by);                                       // the crop, titles and patches turn with it
    void flip(bool sideways);                                  // the crop and patches too; titles stay where they can be read

    QString     edl() const;                                   // for mpv: plays the pieces as one film
    QVariantMap toMap() const;
    static Film fromMap(const QVariantMap& m);
    static Film of(const QString& path, double length);

  private:
    void follow(const Film& before);
};
