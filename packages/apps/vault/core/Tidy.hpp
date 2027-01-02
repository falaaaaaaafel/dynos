// Tidying the Downloads: loose files go into folders by what they are, or by what they are and the year. Nothing is deleted,
// nothing is replaced, and folders stay as they are. What was moved is written to a file before it moves, so all of it can be
// put back later too, after a restart or after the power went in the middle. The idea is from Tepi (MIT, R. Revaldo Vabiansyah).
#pragma once
#include "Files.hpp"
#include <QDateTime>
#include <QStringList>

namespace Tidy {
    enum class By { Kind, KindAndYear };
    struct Loose {
        QString   path, name, folder;                          // the folder that it goes to, below the Downloads: "Pictures", "2026/Pictures"
        qint64    size = 0;
        QDateTime changed;
    };
    inline int     settles = 60;                                // seconds without a change: younger ones may still be written

    QString      folderOf(const QString& mime);                // "Pictures"
    bool         partial(const QString& name);                 // a browser is still working on it
    // What would move; `days`: only what nobody has changed for so long (0: all). Trouble if the folder cannot be read.
    QList<Loose> plan(const QString& downloads, By by, int days, const QDateTime& now = QDateTime::currentDateTime());

    // The record of the last time, a line of JSON for each step. `add` is on the disk before it returns.
    struct Mark { bool folder = false; Files::Bytes a, b; };   // from a to b; or b is a new folder
    class Record {
      public:
        explicit Record(const QString& path) : m_path(path) {}
        static QString usual();                                // in the state folder of the person, which a restart keeps
        void           begin();
        void           add(const Mark& mark);
        QList<Mark>    marks() const;                          // those that can still be undone, in the order they were done
        void           keep(const QList<Mark>& marks);         // empty: the file goes

      private:
        QString m_path;
    };
}
