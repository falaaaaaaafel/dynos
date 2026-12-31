// Writing without losing anything: under a hidden name beside the target, on the disk, and only then in its place.
#pragma once
#include <QByteArray>
#include <QString>
#include <functional>
#include <stdexcept>

struct Trouble : std::runtime_error {                          // what went wrong, in words for people
    explicit Trouble(const QString& s) : std::runtime_error(s.toStdString()), text(s) {}
    QString text;
};

namespace Safe {
    // `write` gets the path to write to. A file that was there keeps its permissions; a link keeps pointing where it does.
    void write(const QString& path, const std::function<void(const QString&)>& make);
    void write(const QString& path, const QByteArray& bytes);
    QByteArray read(const QString& path, qint64 most = 4LL << 30);
    QString    free(const QString& path);                      // "a.png", "a 2.png", ...: the first that is not there yet
    struct Stamp { qint64 size = -1; qint64 changed = 0; quint64 inode = 0; bool operator==(const Stamp&) const = default; };
    Stamp      stamp(const QString& path);                     // is it still the file that was opened?
}
