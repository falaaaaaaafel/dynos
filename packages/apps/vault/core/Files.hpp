// Files as the disk has them: copy, move and delete without losing any. Everything here runs in the background.
// Names are bytes, for a name need not be readable text. Links are never followed. A copy grows under a hidden name
// and gets its own only when it is complete. What goes wrong is thrown as Trouble.
#pragma once
#include "Watch.hpp"
#include <QByteArray>
#include <QList>
#include <sys/stat.h>
#include <vector>

namespace Files {
    using Bytes = QByteArray;

    struct Copied {                                            // what a copy was made of, to see later if it is still the same
        Bytes   path;
        ino_t   inode;
        qint64  size;
        timespec changed;
        bool    folder;
    };
    using Log = std::vector<Copied>;

    Bytes        bytes(const QString& path);
    QString      text(const Bytes& path);
    Bytes        parent(const Bytes& path);
    Bytes        name(const Bytes& path);
    bool         look(const Bytes& path, struct stat* s = nullptr); // at the thing itself, not at what a link points to
    bool         folder(const Bytes& path);                    // a real one, not a link to one
    bool         same(const Bytes& a, const Bytes& b);
    bool         within(const Bytes& path, const Bytes& folder); // `path` is `folder`, or somewhere in it
    QList<Bytes> names(const Bytes& folder);
    Bytes        hiddenName();                                 // for what is not finished yet
    Trouble      trouble(const Bytes& path, int code);

    void measure(const Bytes& path, Watch& watch);             // adds to total and count
    void rename(const Bytes& from, const Bytes& to);           // never over something else: EEXIST
    void makeFolders(const Bytes& path);

    using Ready = std::function<void()>;                       // all is prepared, only the last renaming is left
    void copy(const Bytes& from, const Bytes& to, Watch& watch, Log* log = nullptr, const Ready& ready = {});
    void carry(const Bytes& from, const Bytes& to, Watch& watch, const Ready& ready = {}); // to another disk
    void move(const Bytes& from, const Bytes& to, Watch& watch, const Ready& ready = {});
    void remove(const Bytes& path, Watch& watch);              // for good
    void flush(const Bytes& folder);                           // what was written is on the disk now

    struct Unfinished {                                        // what is not complete does not stay, whatever happens
        Bytes path;                                            // cleared when it is
        ~Unfinished();
    };

    Bytes attribute(const Bytes& path, const char* name);
    bool  setAttribute(const Bytes& path, const char* name, const Bytes& value); // empty: takes it away
}
