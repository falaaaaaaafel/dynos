// Archives: packed, unpacked and looked into by bsdtar, which knows all kinds of them (and bsdcat: one file that was made smaller).
#pragma once
#include "Files.hpp"
#include <QStringList>

namespace Archive {
    using Files::Bytes;
    QStringList formats();                                     // that can be made: "zip", "7z", ...
    bool        is(const QString& mime);                       // can be unpacked
    QStringList flags(const QString& format);                  // that tell bsdtar to write it
    Bytes       compress(const QList<Bytes>& what, const Bytes& into, const QString& name, const QString& format, Watch& watch);
    Bytes       extract(const Bytes& archive, const Bytes& into, Watch& watch); // one thing as it is, several in a folder
    QStringList contents(const Bytes& archive, Watch& watch);
}
