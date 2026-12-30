#include "Trash.hpp"
#include "Homes.hpp"
#include "Names.hpp"

#include <QFile>
#include <QStorageInfo>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace {
    using Files::Bytes;

    Bytes home() { return Files::bytes(Homes::data() + "/Trash"); }

    bool ours(const Bytes& folder) {                           // a real folder that belongs to us: a link could lead anywhere
        struct stat s;
        return Files::look(folder, &s) && S_ISDIR(s.st_mode) && s.st_uid == ::getuid();
    }
    // $top/.Trash/$uid, if the owner of the disk has made .Trash for everyone, else $top/.Trash-$uid.
    QList<Bytes> onDisk(const Bytes& top) {
        struct stat s;
        const auto  id = Bytes::number(::getuid()), root = top == "/" ? Bytes() : top;
        const bool  shared = Files::look(root + "/.Trash", &s) && S_ISDIR(s.st_mode) && (s.st_mode & S_ISVTX);
        return shared ? QList<Bytes>{root + "/.Trash/" + id, root + "/.Trash-" + id} : QList<Bytes>{root + "/.Trash-" + id};
    }
    Bytes diskOf(const Bytes& path) { return Files::bytes(QStorageInfo(Files::text(path)).rootPath()); }

    bool usable(const Bytes& trash) {
        for (const auto& part : {trash, trash + "/files", trash + "/info"})
            if (!ours(part) && ::mkdir(part, 0700) != 0)
                return false;
        return true;
    }

    // Which Trash is for this file, and what its path is called there: relative to the disk it is on.
    std::pair<Bytes, Bytes> trashFor(const Bytes& path) {
        const auto top = diskOf(Files::parent(path));
        Files::makeFolders(Files::bytes(Homes::data()));
        if (top != diskOf(Files::bytes(Homes::data())))
            for (const auto& trash : onDisk(top))
                if (usable(trash))
                    return {trash, path.mid(top == "/" ? 1 : top.size() + 1)};
        if (!usable(home()))
            throw Files::trouble(home(), errno);
        return {home(), path};
    }
    Bytes note(const Bytes& held) { return Files::parent(Files::parent(held)) + "/info/" + Files::name(held) + ".trashinfo"; }
}

Bytes Trash::put(const Bytes& path, Watch& watch) {
    struct stat s;
    if (!Files::look(path, &s))
        throw Files::trouble(path, errno);
    const auto [trash, called] = trashFor(path);
    const auto  text = "[Trash Info]\nPath=" + called.toPercentEncoding("/") + "\nDeletionDate=" + QDateTime::currentDateTime().toString("yyyy-MM-ddTHH:mm:ss").toLatin1() + "\n";
    QString     name = Files::text(Files::name(path));
    while (name.toUtf8().size() > 230)                         // the note needs room for its own ending
        name.chop(1);
    for (int n = 1;; ++n) {
        const Bytes held = trash + "/files/" + Files::bytes(n == 1 ? name : Names::free(name, S_ISDIR(s.st_mode), [&](const QString& at) { return at == name || Files::look(trash + "/files/" + Files::bytes(at)) || Files::look(trash + "/info/" + Files::bytes(at) + ".trashinfo"); }));
        // The note first, as the specification wants it: who creates it owns the name.
        const int f = ::open(note(held), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (f < 0 && errno == EEXIST && n < 1000)
            continue;
        if (f < 0)
            throw Files::trouble(note(held), errno);
        const bool written = ::write(f, text.constData(), text.size()) == text.size();
        const int  code    = errno;
        if (::close(f) || !written) {
            ::unlink(note(held));
            throw Files::trouble(path, written ? errno : code);
        }
        try {
            Files::move(path, held, watch);
            return held;
        } catch (const Trouble& t) {
            ::unlink(note(held));
            if (t.code != EEXIST || n >= 1000)
                throw;
        } catch (...) {
            ::unlink(note(held));
            throw;
        }
    }
}

void Trash::forget(const Bytes& held) { ::unlink(note(held)); }

Trash::Item Trash::item(const Bytes& held) {
    Item  item{held, {}, {}};
    QFile f(Files::text(note(held)));
    if (!f.open(QIODevice::ReadOnly))
        return item;
    for (const auto& line : f.read(64 * 1024).split('\n')) {
        if (line.startsWith("Path=") && item.origin.isEmpty())
            item.origin = Files::text(Bytes::fromPercentEncoding(line.mid(5).trimmed()));
        else if (line.startsWith("DeletionDate="))
            item.when = QDateTime::fromString(QString::fromLatin1(line.mid(13).trimmed()), Qt::ISODate);
    }
    const auto trash = Files::parent(Files::parent(held));
    if (trash == home() || item.origin.isEmpty()) {
        if (!item.origin.startsWith('/'))
            item.origin.clear();
        return item;
    }
    // A disk that comes from elsewhere may only bring things back onto itself.
    const auto above = Files::parent(trash), top = Files::name(above) == ".Trash" ? Files::parent(above) : above;
    const auto root  = top == "/" ? QString() : Files::text(top);
    const auto path  = QDir::cleanPath(item.origin.startsWith('/') ? item.origin : root + '/' + item.origin);
    item.origin      = path.startsWith(root + '/') ? path : QString();
    return item;
}

QList<Bytes> Trash::folders() {
    QList<Bytes> all;
    if (ours(home()))
        all << home();
    for (const auto& disk : QStorageInfo::mountedVolumes())
        if (disk.isReady())
            for (const auto& trash : onDisk(Files::bytes(disk.rootPath())))
                if (ours(trash) && !all.contains(trash))
                    all << trash;
    return all;
}

QList<Trash::Item> Trash::all() {
    QList<Item> all;
    for (const auto& trash : folders())
        if (Files::folder(trash + "/files"))
            for (const auto& name : Files::names(trash + "/files"))
                all << item(trash + "/files/" + name);
    return all;
}

void Trash::empty(Watch& watch) {
    for (const auto& trash : folders()) {
        for (const auto& part : {trash + "/files", trash + "/info"}) { // a note goes after its thing, never before
            if (!Files::folder(part))
                continue;
            for (const auto& name : Files::names(part)) {
                if (part.endsWith("/info") && Files::look(trash + "/files/" + name.chopped(qMin(name.size(), 10))))
                    continue;                                  // its thing could not be deleted
                try {
                    Files::remove(part + '/' + name, watch);
                } catch (const Trouble& t) {
                    watch.tell(t);
                }
            }
        }
    }
}
