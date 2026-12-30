// One line of a listing: what there is to say about a file without opening it.
#pragma once
#include <QDateTime>
#include <QStringList>
#include <QVariantMap>
#include <functional>
#include <optional>

struct Entry {
    QString     name, path, mime;
    QString     key;                                           // to sort by, see Names::sortKey
    QString     group;                                         // "folder", "image", "code"...
    QString     where;                                         // its folder, where not all are from the same one
    QStringList tags;
    qint64      size = 0, modified = 0, created = 0;           // bytes, seconds since 1970
    bool        folder = false, link = false, broken = false, hidden = false, writable = true;

    QVariantMap map() const;                                   // for QML, with the texts as they are shown
    bool        operator==(const Entry&) const = default;
};

namespace Entries {
    QList<Entry>         in(const QString& folder);            // Trouble if it cannot be read
    std::optional<Entry> of(const QString& path);
    QString              groupOf(const QString& mime);         // of a type
    QString              groupName(const QString& group);      // "Images"
    QStringList          groups();                             // all of them, in the order they are listed
}

// How things are written, everywhere the same.
namespace Say {
    QString size(qint64 bytes);                                // "1.2 MB"
    QString date(qint64 seconds);                              // "Today at 14:05"
    QString count(qint64 n, const QString& one);               // "1 item", "2 items"
    QString kind(const Entry& e);                              // "PNG image"
}
