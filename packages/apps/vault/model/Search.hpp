// Looks for files below a folder: by name, kind, date, size, tag and by what is written in them.
#pragma once
#include "Entry.hpp"
#include <atomic>
#include <memory>

struct Query {
    QString root;                                              // where to begin
    QString text;                                              // all of its words are in the name, or it is in the file
    bool    inside = false;                                    // look into the files, not at their names
    QString group, tag;                                        // "image", "Red"; empty: any
    qint64  after = 0, before = 0;                             // changed: seconds since 1970; 0: any
    qint64  least = -1, most = -1;                             // bytes; -1: any
    bool    hidden = false;

    static Query from(const QVariantMap& map);
    QVariantMap  map() const;
    bool         empty() const;
};

using Stop = std::shared_ptr<std::atomic<bool>>;

namespace Search {
    using Found = std::function<void(const QList<Entry>&)>;    // a few at a time, while it goes on
    constexpr int MOST = 10000;                                // nobody reads more
    void run(const Query& query, const Stop& stop, const Found& found);
}
