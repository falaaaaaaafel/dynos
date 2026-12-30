// The names of files: their order, a free one beside others, and new ones for many at once.
#pragma once
#include <QDateTime>
#include <QString>
#include <QVariantMap>
#include <functional>

namespace Names {
    QString plain(const QString& text);                        // without case and accents, for searching
    QString sortKey(const QString& name);                      // compare these, and file2 comes before file10
    qsizetype ending(const QString& name);                     // where ".pdf" or ".tar.gz" begins; the length if there is none
    QString wrong(const QString& name);                        // why this cannot be a name; empty if it can

    using Taken = std::function<bool(const QString&)>;
    QString free(const QString& name, bool folder, const Taken& taken); // "a.txt", "a 2.txt", "a 3.txt"
    QString copyOf(const QString& name, bool folder, const Taken& taken); // "a copy.txt", "a copy 2.txt"

    // Many at once. how: { mode: "replace", find, with, exact } | { mode: "add", text, before }
    //                  | { mode: "count", base, start, digits, before } | { mode: "date", base, before }
    struct File {
        QString   name;
        bool      folder = false;
        QDateTime date;
    };
    QStringList renamed(const QList<File>& files, const QVariantMap& how);
    // For each of them why it cannot be; empty if all is well. `taken`: names in the folder that are not among them.
    QStringList problems(const QList<File>& files, const QStringList& to, const Taken& taken);
}
