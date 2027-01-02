// What the user wants done with files, and what became of it. An Order runs from its beginning to its end in the thread
// that calls carryOut(). All that can be undone leaves steps behind; undoing them leaves steps again, for redoing.
#pragma once
#include "Watch.hpp"
#include <QByteArray>
#include <QStringList>
#include <QVariantMap>

struct Step {
    enum Kind {
        Moved,                                                 // from a to b
        Made,                                                  // b is new
        Trashed,                                               // a is in the Trash, held as b
        Dropped,                                               // the empty folder a is gone; it had the tags `before` and the permissions `after`
        Tagged,                                                // the tags of a were `before` and are `after`
        Allowed,                                               // the same with its permissions
        Founded                                                // b is a new folder for others: undoing takes it away only if it is empty
    } kind;
    QByteArray a, b;
    QVariant   before, after;
};

struct Order {
    enum Verb { Copy, Move, Duplicate, Link, NewFolder, NewFile, Rename, Trash, Restore, Delete, EmptyTrash, Compress, Extract, Convert, Tag, Allow, Tidy, Untidy, Reverse };
    Verb        verb;
    QStringList what;                                          // paths
    QString     into;                                          // a folder
    QStringList names;                                         // new names; tags
    QVariantMap how;                                           // for Convert, Compress, Tag, Allow and Tidy
    QList<Step> steps;                                         // for Reverse
    QString     title;                                         // what Undo says it is about: "Copy of 3 items"

    bool quick() const;                                        // done at once: it need not wait for a long copy
};

struct Outcome {
    QList<Step> steps;
    QStringList made;                                          // what is there now, to select it
    QStringList troubles;
    bool        stopped = false;
};

Outcome carryOut(const Order& order, Watch& watch);
