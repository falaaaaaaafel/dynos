// How a recording is made: the arguments for ffmpeg, wf-recorder and the recorder of DynoShell. Everything goes into
// Matroska files, which stay readable when the power fails or the disk is full; Bake::join wraps them up afterwards.
#pragma once
#include "Tool.hpp"
#include <QRect>
#include <QVariant>

namespace Take {
    struct Device { QString id, name; };                       // of a camera "/dev/video0", of a sound source its name
    QList<Device> cameras(const QString& root = "/sys/class/video4linux"); // those that give pictures
    QList<Device> sounds(const QByteArray& pactl);             // microphones, from `pactl -f json list sources`
    Call          askSounds();

    struct Shot {                                              // what the user has chosen
        QString kind;                                          // film, sound, screen
        QString camera, microphone;                            // "": none
        bool    system = false;                                // the sound of the computer
        QString what = "screen";                               // screen, region, window
        QString output, address;                               // of the compositor
        QRect   region;                                        // over all outputs
        bool    pointer = true, mirror = false, hardware = false;
        bool    frugal = false;                                // by the encoder alone: 3 % of what draws the screen, not 22 %, at 2560x1600
        bool    lossless = false;                              // sound without loss
        int     high = 0;                                      // of the camera's picture
        static Shot fromMap(const QVariantMap& m);
    };
    // The preview of the camera comes as raw pictures of SEEN, the sound as raw samples or as lines of the level filter.
    inline constexpr QSize SEEN{960, 540};
    // `file` empty: only look and listen. `wait`: seconds until it is written, for the countdown.
    Call camera(const Shot& shot, const QString& file, double wait = 0);
    Call sound(const Shot& shot, const QString& file, double wait = 0);
    Call screen(const Shot& shot, const QString& file, const QString& source, const QString& windowRecorder);
    // Which source is given to the screen recorder; for microphone and computer together they are mixed first.
    QStringList mixing(const Shot& shot);                      // the modules pactl has to load, one per entry
    QString     sourceOf(const Shot& shot);
    bool        needsWindowRecorder(const Shot& shot);         // what wf-recorder cannot do
    double      level(const QByteArray& line, bool* peak);     // dBFS from a line of the level filter; −999: another line
    QString     ending(const Shot& shot);                      // of the finished file
}
