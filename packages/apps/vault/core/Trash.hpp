// The Trash after the specification of freedesktop.org: one at home, and one on each other disk, so that nothing has to
// be copied to throw it away. Next to each thing lies a note that says where it was.
#pragma once
#include "Files.hpp"
#include <QDateTime>

namespace Trash {
    using Files::Bytes;
    struct Item {
        Bytes     held;                                        // where it is now
        QString   origin;                                      // where it was; empty if the note is lost
        QDateTime when;
    };

    Bytes        put(const Bytes& path, Watch& watch);         // returns where it is held
    void         forget(const Bytes& held);                    // the note, when the thing has left the Trash
    Item         item(const Bytes& held);
    QList<Bytes> folders();                                    // the Trashes there are, with `files` and `info` in them
    QList<Item>  all();
    void         empty(Watch& watch);                          // for good
}
