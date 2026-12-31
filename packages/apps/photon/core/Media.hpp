// What is a film, a song or a playlist, and how times, sizes and addresses are written.
#pragma once
#include <QStringList>

namespace Media {
    bool        isFilm(const QString& path);
    bool        isSound(const QString& path);
    bool        isList(const QString& path);
    bool        isWords(const QString& path);                  // subtitles
    bool        isAddress(const QString& what);                // http://…, not a path
    QString     wrongAddress(const QString& what);             // why it cannot be opened; empty if it can
    bool        before(const QString& a, const QString& b);    // as people count: "Part 2" comes before "Part 10"
    QStringList in(const QString& folder);                     // the films and songs of a folder, in that order
    QStringList filter(const char* kind);                      // "*.mp4", … for "film", "sound", "words" and "all"

    QString name(const QString& what);                         // without folder and ending
    QString place(const QString& path);                        // its folder; the home folder is ~
    QString clock(double seconds, int digits = 0);             // 4:07, 1:02:03.5
    double  seconds(const QString& text, double whole, double now = 0); // "1:02:03.5", "90", "50%", "+10"; −1: no time
    QString size(double bytes);                                // 1.4 GB
    QString rate(double bitsPerSecond);                        // 12.5 Mbit/s
    QString ratio(double wide, double high);                   // 16:9, 2.39:1
    QString freeName(const QString& folder, const QString& base, const QString& ending); // a path where nothing is yet
    QString safeName(const QString& text);                     // without what a file name cannot have
}
