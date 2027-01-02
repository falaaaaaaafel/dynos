// A copy of a picture or a PDF that stays below a size, for places that take no larger file. It is as good as the limit
// allows, and never worse than one can read: where that is not enough, nothing is made and the smallest size is said.
// The idea and the four limits are those of Tepi (MIT, R. Revaldo Vabiansyah); how it is done is ours.
#pragma once
#include "Tools.hpp"
#include <QList>

namespace Fit {
    inline const QList<qint64> LIMITS = {200'000, 500'000, 1'000'000, 2'000'000}; // a KB of 1000 bytes: the strictest way to count

    QString     label(qint64 bytes);                           // "200 KB", "1.5 MB": rounded up, so it never flatters
    QStringList tools(const QString& from);                    // what it takes; empty: nobody knows how
    QString     ending(const QString& from);                   // "pdf" or "jpg"
    // `in` becomes `out`, below `most` bytes. Steps in between go to the folder `step`. Trouble if it cannot be done.
    void        make(const QString& from, const QString& in, const QString& out, const QString& step, qint64 most, const QString& name, Watch& watch);
}
