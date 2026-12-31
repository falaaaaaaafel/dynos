#include "Listing.hpp"
#include "../core/Files.hpp"
#include "../core/Names.hpp"
#include "../core/Trash.hpp"
#include "Recent.hpp"

#include <QDir>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStorageInfo>
#include <QtConcurrentRun>
#include <cerrno>

Listing::Listing(QObject* parent) : QObject(parent) {
    m_soon.setSingleShot(true);
    m_soon.setInterval(120);                                   // a program that unpacks changes a folder a thousand times
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, [this](const QString& folder) {
        if (m_stale.isEmpty())
            m_since.start();
        m_stale << folder;
        if (!m_soon.isActive() || m_since.elapsed() < std::max<qint64>(500, 4 * m_took)) // one that never pauses is looked at twice a second, a very large one less often
            m_soon.start();
    });
    connect(&m_soon, &QTimer::timeout, this, [this] {
        for (const auto& folder : std::exchange(m_stale, {}))
            if (m_location.startsWith('/'))
                read(folder);
            else
                look();
    });
    connect(&m_found, &QFutureWatcherBase::resultsReadyAt, this, [this](int from, int to) {
        if (m_sought != m_turn)                                // the search was left for a folder
            return;
        for (int i = from; i < to; ++i)
            m_read[m_location] += m_found.resultAt(i);
        arrange();
    });
    connect(&m_found, &QFutureWatcherBase::finished, this, [this] {
        if (m_sought != m_turn)
            return;
        m_seen = true;
        work(false);
        arrange();
    });
}
Listing::~Listing() {
    if (m_stop)
        *m_stop = true;
}

QString Listing::title() const {
    if (m_location == "trash:")
        return "Trash";
    if (m_location == "recent:")
        return "Recents";
    if (m_location.startsWith("tag:"))
        return m_location.mid(4);
    if (m_location.startsWith("search:"))
        return "Search";
    return m_location == "/" ? QStringLiteral("Computer") : m_location == QDir::homePath() ? QStringLiteral("Home") : QFileInfo(m_location).fileName();
}

void Listing::setLocation(const QString& to) {
    const auto clean = to.startsWith('/') ? QDir::cleanPath(to) : to;
    if (clean == m_location)
        return;
    m_location = clean;
    m_read.clear();
    m_open.clear();
    m_under.clear();
    m_again.clear();
    m_stale.clear();
    m_picked.clear();
    m_wanted.clear();
    m_current.clear();
    m_anchor.clear();
    m_error.clear();
    m_room.clear();
    m_seen = false;
    ++m_turn;
    if (m_stop)
        *m_stop = true;
    if (const auto old = m_watch.directories(); !old.isEmpty())
        m_watch.removePaths(old);
    emit locationChanged();
    emit picksChanged();
    arrange();
    reload();
}
void Listing::setHidden(bool h) {
    if (h != m_hidden && !m_location.startsWith('/')) {        // a search did not look at them
        m_hidden = h;
        emit arrangedChanged();
        return reload();
    }
    set(m_hidden, h);
}
void Listing::reload() {
    if (!m_location.startsWith('/'))
        return look();
    read(m_location);
    for (const auto& folder : std::as_const(m_open))
        read(folder);
}
void Listing::work(bool busy) {
    if (busy == m_busy)
        return;
    m_busy = busy;
    emit busyChanged();
}

// ---- reading, in the background --------------------------------------------------------------------------------------
void Listing::read(const QString& folder) {
    if (m_under.contains(folder)) {
        m_again << folder;
        return;
    }
    if (m_under.isEmpty())
        m_reading.start();
    m_under << folder;
    if (!m_watch.directories().contains(folder))
        m_watch.addPath(folder);                               // before reading: nothing is missed in between
    work(true);
    QtConcurrent::run([folder]() -> Reading {
        try { return {folder, Entries::in(folder), {}, false}; } catch (const Trouble& t) { return {folder, {}, t.what, t.code == ENOENT || t.code == ENOTDIR}; }
    }).then(this, [this, turn = m_turn](const Reading& r) {
        if (turn == m_turn)
            arrived(r);
    });
}
void Listing::arrived(const Reading& r) {
    m_under.remove(r.folder);
    if (m_again.remove(r.folder))
        read(r.folder);
    work(!m_under.isEmpty());
    if (r.gone && r.folder == m_location && m_seen) {          // deleted while it was shown: go to what is left of the way
        auto up = QFileInfo(m_location).path();
        while (up != "/" && !QFileInfo(up).isDir())
            up = QFileInfo(up).path();
        return setLocation(up);
    }
    if (r.folder == m_location) {
        m_seen  = true;
        m_error = r.error;
        m_room  = Say::size(QStorageInfo(m_location).bytesAvailable()) + " available";
    } else if (!r.error.isEmpty())
        m_open.remove(r.folder);
    m_read[r.folder] = r.entries;
    arrange();
    m_took = m_reading.elapsed();
}

void Listing::look() {
    if (m_stop)
        *m_stop = true;
    m_stop   = std::make_shared<std::atomic<bool>>(false);
    m_sought = m_turn;
    if (m_location == "trash:")
        for (const auto& trash : Trash::folders())
            m_watch.addPath(Files::text(trash) + "/files");
    m_read[m_location].clear();
    work(true);
    m_found.setFuture(QtConcurrent::run([stop = m_stop, where = m_location, hidden = m_hidden](QPromise<QList<Entry>>& promise) {
        QList<Entry> all;
        if (where == "trash:") {
            for (const auto& item : Trash::all())
                if (auto e = Entries::of(Files::text(item.held))) {
                    if (!item.origin.isEmpty())
                        e->name = QFileInfo(item.origin).fileName();
                    e->where    = item.origin.isEmpty() ? QString() : QFileInfo(item.origin).path();
                    e->modified = item.when.isValid() ? item.when.toSecsSinceEpoch() : e->modified;
                    e->hidden   = false;                       // everything in the Trash is shown
                    e->key      = Names::sortKey(e->name);
                    all << *e;
                }
        } else if (where == "recent:") {
            for (const auto& path : Recent::all())
                if (auto e = Entries::of(path)) {
                    e->where = QFileInfo(path).path();
                    all << *e;
                }
        } else {
            Query q;
            if (where.startsWith("tag:")) {
                q.root = QDir::homePath();
                q.tag  = where.mid(4);
            } else
                q = Query::from(QJsonDocument::fromJson(where.mid(7).toUtf8()).object().toVariantMap());
            q.hidden = hidden;
            Search::run(q, stop, [&](const QList<Entry>& some) { promise.addResult(some); });
        }
        if (!all.isEmpty())
            promise.addResult(all);
    }));
}

// ---- order -----------------------------------------------------------------------------------------------------------
bool Listing::before(const Entry& a, const Entry& b) const {
    if (m_foldersFirst && a.folder != b.folder)
        return a.folder;
    const auto by = [&](const auto& x, const auto& y, bool larger) { return x != y ? ((larger ? x > y : x < y) != m_backwards) : a.key < b.key; };
    if (m_sort == "modified")
        return by(a.modified, b.modified, true);               // the newest and the largest first
    if (m_sort == "created")
        return by(a.created, b.created, true);
    if (m_sort == "size")
        return by(a.size, b.size, true);
    if (m_sort == "kind")
        return by(a.group + a.mime, b.group + b.mime, false);
    if (m_sort == "tags")
        return a.tags.isEmpty() != b.tags.isEmpty() ? b.tags.isEmpty() : by(a.tags.value(0), b.tags.value(0), false);
    return (a.key < b.key) != m_backwards && a.key != b.key;
}

std::pair<int, QString> Listing::section(const Entry& e) const {
    if (m_grouping == "kind")
        return {int(Entries::groups().indexOf(e.group)), Entries::groupName(e.group)};
    if (m_grouping == "tag")
        return e.tags.isEmpty() ? std::pair{1 << 20, QStringLiteral("No Tags")} : std::pair{int(e.tags.first()[0].unicode()), e.tags.first()};
    if (m_grouping == "size") {
        if (e.folder)
            return {0, "Folders"};
        const std::pair<qint64, const char*> steps[] = {{1000000000, "Over 1 GB"}, {100000000, "100 MB to 1 GB"}, {1000000, "1 MB to 100 MB"}, {1, "Under 1 MB"}, {0, "Empty"}};
        int n = 1;
        for (const auto& [least, name] : steps)
            if (++n; e.size >= least)
                return {n, name};
    }
    const auto day = QDateTime::fromSecsSinceEpoch(e.modified).date(), today = QDate::currentDate();
    const auto ago = day.daysTo(today);
    if (ago <= 0) return {0, "Today"};
    if (ago == 1) return {1, "Yesterday"};
    if (ago <= 7) return {2, "Previous 7 Days"};
    if (ago <= 30) return {3, "Previous 30 Days"};
    if (day.year() == today.year()) return {4 + 12 - day.month(), QLocale(QLocale::English).standaloneMonthName(day.month())};
    return {20 + today.year() - day.year(), QString::number(day.year())};
}

void Listing::lay(const QString& folder, int depth) {
    QList<const Entry*> all;
    for (const auto& e : std::as_const(m_read[folder]))
        if (m_hidden || !e.hidden)
            all << &e;
    const bool                                   grouped = depth == 0 && !m_grouping.isEmpty();
    QHash<const Entry*, std::pair<int, QString>> sections;
    if (grouped)
        for (const auto* e : all)
            sections[e] = section(*e);
    std::sort(all.begin(), all.end(), [&](const Entry* a, const Entry* b) {
        if (grouped && sections[a] != sections[b])
            return sections[a] < sections[b];
        return before(*a, *b);
    });
    QString title;
    for (const auto* e : all) {
        if (grouped && (m_sections.isEmpty() || sections[e].second != title)) {
            title = sections[e].second;
            m_sections << QVariantMap{{"title", title}, {"first", int(m_rows.size())}};
        }
        const bool open = m_open.contains(e->path);
        m_places[e->path] = int(m_rows.size());
        m_rows << Row{*e, depth, open};
        if (open && m_read.contains(e->path))
            lay(e->path, depth + 1);
    }
}

void Listing::arrange() {
    m_rows.clear();
    m_places.clear();
    m_sections.clear();
    lay(m_location, 0);
    for (qsizetype i = 0; i < m_sections.size(); ++i) {
        auto       s    = m_sections[i].toMap();
        const auto next = i + 1 < m_sections.size() ? m_sections[i + 1].toMap()["first"].toInt() : count();
        s["count"]      = next - s["first"].toInt();
        m_sections[i]   = s;
    }
    const auto many = m_picked.size();
    m_picked.removeIf([this](const QString& path) { return !m_places.contains(path); });
    ++m_revision;
    emit changed();
    QStringList there;
    for (const auto& path : std::as_const(m_wanted))
        if (m_places.contains(path))
            there << path;
    if (!there.isEmpty()) {
        m_wanted.clear();
        pickPaths(there);
        emit appeared(indexOf(there.first()));
    } else if (many != m_picked.size())
        emit picksChanged();
}

QVariantMap Listing::get(int i) const {
    if (i < 0 || i >= count())
        return {};
    auto map     = m_rows[i].entry.map();
    map["depth"] = m_rows[i].depth;
    map["open"]  = m_rows[i].open;
    return map;
}
int Listing::seek(const QString& typed) const {
    const auto want = Names::plain(typed);
    int        best = -1;
    for (int i = 0; i < count(); ++i) {
        const auto name = Names::plain(m_rows[i].entry.name);
        if (name.startsWith(want))
            return i;
        if (name > want && (best < 0 || name < Names::plain(m_rows[best].entry.name)))
            best = i;
    }
    return best;
}
void Listing::unfold(int i, bool open) {
    if (i < 0 || i >= count() || !m_rows[i].entry.folder || m_rows[i].open == open)
        return;
    const auto path = m_rows[i].entry.path;
    if (open) {
        m_open << path;
        read(path);
    } else {
        const auto inside = path + '/';
        m_open.removeIf([&](const QString& p) { return p == path || p.startsWith(inside); });
        m_read.removeIf([&](const auto& it) { return it.key() == path || it.key().startsWith(inside); });
        for (const auto& watched : m_watch.directories())
            if (watched == path || watched.startsWith(inside))
                m_watch.removePath(watched);
    }
    arrange();
}

// ---- what is chosen --------------------------------------------------------------------------------------------------
void Listing::pick(int i, bool toggle, bool range) {
    m_wanted.clear();                                          // the user has something else in mind by now
    if (i < 0 || i >= count())
        return pickNone();
    const auto path = m_rows[i].entry.path;
    if (range) {
        const int from = qMax(0, indexOf(m_anchor));
        m_picked.clear();
        for (int n = qMin(from, i); n <= qMax(from, i); ++n)
            m_picked << m_rows[n].entry.path;
    } else if (toggle) {
        if (!m_picked.remove(path))
            m_picked << path;
        m_anchor = path;
    } else {
        m_picked = {path};
        m_anchor = path;
    }
    m_current = path;
    emit picksChanged();
}
void Listing::pickMany(const QList<int>& all, bool toggle) {
    m_wanted.clear();
    m_picked = toggle ? m_before : QSet<QString>{};
    for (const int i : all)
        if (i >= 0 && i < count()) {
            const auto& path = m_rows[i].entry.path;
            if (!toggle || !m_picked.remove(path))
                m_picked << path;
            m_current = path;
        }
    emit picksChanged();
}
void Listing::pickPaths(const QStringList& paths) {
    m_picked.clear();
    m_wanted.clear();
    for (const auto& path : paths)
        if (m_places.contains(path)) {
            m_picked << path;
            m_current = m_anchor = path;
        } else
            m_wanted << path;
    emit picksChanged();
}
void Listing::pickAll() {
    for (const auto& row : std::as_const(m_rows))
        m_picked << row.entry.path;
    emit picksChanged();
}
void Listing::pickNone() {
    m_wanted.clear();
    m_picked.clear();
    m_current.clear();
    m_anchor.clear();
    emit picksChanged();
}
QStringList Listing::paths() const {
    QStringList all;
    for (const auto& row : m_rows)
        if (m_picked.contains(row.entry.path))
            all << row.entry.path;
    return all;
}
QVariantList Listing::chosen(int most) const {
    QVariantList all;
    for (const auto& row : m_rows)
        if (all.size() < most && m_picked.contains(row.entry.path))
            all << row.entry.map();
    return all;
}
QString Listing::summary() const {
    if (m_picked.isEmpty())
        return Say::count(count(), "item") + (m_room.isEmpty() ? QString() : ", " + m_room);
    qint64 size    = 0;
    bool   folders = false;
    for (const auto& row : m_rows)
        if (m_picked.contains(row.entry.path)) {
            size += row.entry.size;
            folders |= row.entry.folder;
        }
    return QStringLiteral("%1 of %2 selected").arg(m_picked.size()).arg(count()) + (folders ? QString() : ", " + Say::size(size));
}
