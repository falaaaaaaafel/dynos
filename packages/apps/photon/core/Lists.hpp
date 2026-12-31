// Playlists as files: M3U, PLS and XSPF are read, M3U8 is written.
#pragma once
#include <QList>
#include <QString>

struct Entry {
    QString path;                                              // a file, or an address
    QString title;                                             // empty: its name
    double  length = -1;                                       // in seconds, if somebody says so
    bool    remote() const;                                    // an address: played only when the user picks it
    bool    operator==(const Entry&) const = default;
};

namespace Lists {
    inline constexpr int MOST = 10000;                         // entries
    QList<Entry> read(const QString& path);                    // empty if there is nothing in it, or it is no playlist
    QList<Entry> parse(const QByteArray& text, const QString& ending, const QString& folder);
    QByteArray   write(const QList<Entry>& all, const QString& folder); // paths below `folder` as they are from there
}
