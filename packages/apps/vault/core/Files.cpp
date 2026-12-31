#include "Files.hpp"
#include "Disk.hpp"

#include <QRandomGenerator>
#include <cerrno>
#include <cstring>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>

using namespace Files;
using namespace Disk;

namespace {
    constexpr int FOLDER = O_RDONLY | O_DIRECTORY | O_CLOEXEC;

    struct Fd {
        int n;
        explicit Fd(int n) : n(n) {}
        Fd(const Fd&) = delete;
        ~Fd() { shut(); }
        operator int() const { return n; }
        int shut() {                                           // a network disk says only now that it was full
            const int r = n < 0 ? 0 : ::close(n);
            n = -1;
            return r;
        }
    };

    QString shown(const Bytes& path) { return QStringLiteral("“%1”").arg(text(name(path))); }
    Trouble writing(const Bytes& path, int code) {             // what the target cannot do for this file, it cannot for the next
        auto t  = trouble(path, code);
        t.final = code != EFBIG && code != EEXIST && code != ENAMETOOLONG && code != EINVAL && code != EILSEQ;
        return t;
    }

    QList<Bytes> namesIn(int folder, const Bytes& path) {
        const int again = ::openat(folder, ".", FOLDER);       // closedir closes it, and the place in it is our own
        DIR*      dir   = again < 0 ? nullptr : ::fdopendir(again);
        if (!dir)
            throw trouble(path, errno);
        QList<Bytes> all;
        errno = 0;
        while (const dirent* e = ::readdir(dir))
            if (std::strcmp(e->d_name, ".") != 0 && std::strcmp(e->d_name, "..") != 0)
                all << Bytes(e->d_name);
        const int code = errno;
        ::closedir(dir);
        if (code)
            throw trouble(path, code);
        return all;
    }

    // Times, permissions and attributes, as far as the other disk can keep them: a USB stick often cannot.
    void dress(int in, int out, const struct stat& s) {
        if (const auto size = listOf(in, nullptr, 0); size > 0) {
            Bytes list(size, 0);
            list.resize(qMax<ssize_t>(0, listOf(in, list.data(), list.size())));
            for (const auto& name : list.split('\0')) {
                const auto many = name.isEmpty() ? -1 : getOf(in, name.constData(), nullptr, 0);
                if (many < 0)
                    continue;
                Bytes value(many, 0);
                if (getOf(in, name.constData(), value.data(), value.size()) == many)
                    setOf(out, name.constData(), value);
            }
        }
        ::fchmod(out, s.st_mode & 01777);                      // not setuid: the copy belongs to someone else
        const timespec times[2] = {read(s), modified(s)};
        ::futimens(out, times);
    }

    class Copier {
      public:
        Copier(Watch& watch, Log* log) : m_watch(watch), m_log(log) {}

        void entry(int from, const Bytes& name, int to, const Bytes& as, const Bytes& path) {
            m_watch.pass();
            m_watch.at(text(Files::name(path)));
            struct stat s;
            if (::fstatat(from, name, &s, AT_SYMLINK_NOFOLLOW))
                throw trouble(path, errno);
            if (S_ISREG(s.st_mode))
                file(from, name, to, as, path, s);
            else if (S_ISDIR(s.st_mode))
                folder(from, name, to, as, path, s);
            else if (S_ISLNK(s.st_mode))
                link(from, name, to, as, path, s);
            else
                throw Trouble{shown(path) + " is a device or a connection. These cannot be copied."};
            ++m_watch.items;
            if (m_log)
                m_log->push_back({path, s.st_ino, s.st_size, modified(s), S_ISDIR(s.st_mode)});
        }

      private:
        void file(int from, const Bytes& name, int to, const Bytes& as, const Bytes& path, struct stat& s) {
            Fd in(::openat(from, name, O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC));
            if (in < 0 || ::fstat(in, &s))
                throw trouble(path, errno);
            Fd out(::openat(to, as, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600));
            if (out < 0)
                throw writing(path, errno);
            try {
                if (clone(in, out))
                    m_watch.done += s.st_size;
                else
                    pour(in, out, path);
                dress(in, out, s);
                if (out.shut())
                    throw writing(path, errno);
            } catch (...) {                                    // half a file is worse than none
                ::unlinkat(to, as, 0);
                throw;
            }
        }
        void pour(int in, int out, const Bytes& path) {
            for (;;) {
                m_watch.pass();
                const auto got = ::read(in, m_room.data(), m_room.size());
                if (got < 0 && errno == EINTR)
                    continue;
                if (got < 0)
                    throw trouble(path, errno);
                if (got == 0)
                    return;
                for (ssize_t put = 0; put < got;) {
                    const auto n = ::write(out, m_room.data() + put, got - put);
                    if (n < 0 && errno != EINTR)
                        throw writing(path, errno);
                    put += qMax<ssize_t>(n, 0);
                }
                m_watch.done += got;
            }
        }
        void folder(int from, const Bytes& name, int to, const Bytes& as, const Bytes& path, struct stat& s) {
            Fd in(::openat(from, name, FOLDER | O_NOFOLLOW));
            if (in < 0 || ::fstat(in, &s))
                throw trouble(path, errno);
            if (::mkdirat(to, as, 0700))
                throw writing(path, errno);
            Fd out(::openat(to, as, FOLDER | O_NOFOLLOW));
            if (out < 0)
                throw writing(path, errno);
            for (const auto& child : namesIn(in, path)) {
                try {
                    entry(in, child, out, child, path + '/' + child);
                } catch (const Trouble& t) {                   // one that cannot be read does not stop the others
                    if (t.final)
                        throw;
                    m_watch.tell(t);
                }
            }
            dress(in, out, s);
        }
        void link(int from, const Bytes& name, int to, const Bytes& as, const Bytes& path, const struct stat& s) {
            Bytes      where(64 * 1024, 0);
            const auto size = ::readlinkat(from, name, where.data(), where.size());
            if (size < 0)
                throw trouble(path, errno);
            where.resize(size);
            if (::symlinkat(where, to, as))
                throw errno == EPERM || errno == ENOTSUP ? Trouble{shown(path) + ": This disk cannot hold links."} : writing(path, errno);
            const timespec times[2] = {read(s), modified(s)};
            ::utimensat(to, as, times, AT_SYMLINK_NOFOLLOW);
        }

        Watch&            m_watch;
        Log*              m_log;
        std::vector<char> m_room = std::vector<char>(1 << 20);
    };

    // Deletes without ever leaving the folder: each step goes from an open folder to a name in it. True: all is gone.
    bool wipe(int dir, const Bytes& name, const Bytes& path, dev_t disk, Watch& watch) {
        watch.pass();
        struct stat s;
        if (::fstatat(dir, name, &s, AT_SYMLINK_NOFOLLOW))
            throw trouble(path, errno);
        const bool folder = S_ISDIR(s.st_mode);
        if (folder) {
            if (mounted(dir, name, s, disk))
                throw Trouble{shown(path) + " is a disk of its own. Eject it first."};
            if (s.st_uid == ::geteuid() && (s.st_mode & 0700) != 0700) // locked by its owner, who now wants it gone
                ::fchmodat(dir, name, s.st_mode | 0700, AT_SYMLINK_NOFOLLOW);
            Fd in(::openat(dir, name, FOLDER | O_NOFOLLOW));
            if (in < 0)
                throw trouble(path, errno);
            bool all = true;
            for (const auto& child : namesIn(in, path)) {
                try {
                    all = wipe(in, child, path + '/' + child, disk, watch) && all;
                } catch (const Trouble& t) {
                    watch.tell(t);
                    all = false;
                }
            }
            if (!all)
                return false;
        }
        if (::unlinkat(dir, name, folder ? AT_REMOVEDIR : 0))
            throw trouble(path, errno);
        ++watch.items;
        if (S_ISREG(s.st_mode))
            watch.done += s.st_size;
        return true;
    }
}

// ---- names and looks --------------------------------------------------------------------------------------------------
Bytes Files::bytes(const QString& path) { return path.toUtf8(); }
QString Files::text(const Bytes& path) { return QString::fromUtf8(path); }
Bytes Files::name(const Bytes& path) { return path.mid(path.lastIndexOf('/') + 1); }
Bytes Files::parent(const Bytes& path) { return path.lastIndexOf('/') > 0 ? path.left(path.lastIndexOf('/')) : Bytes("/"); }
Bytes Files::hiddenName() { return ".vault-part-" + Bytes::number(QRandomGenerator::global()->generate(), 16).rightJustified(8, '0'); }

bool Files::look(const Bytes& path, struct stat* s) {
    struct stat own;
    return ::lstat(path, s ? s : &own) == 0;
}
bool Files::folder(const Bytes& path) {
    struct stat s;
    return look(path, &s) && S_ISDIR(s.st_mode);
}
bool Files::same(const Bytes& a, const Bytes& b) {
    struct stat x, y;
    return look(a, &x) && look(b, &y) && x.st_dev == y.st_dev && x.st_ino == y.st_ino;
}
bool Files::within(const Bytes& path, const Bytes& folder) {
    char* real = ::realpath(path, nullptr);
    Bytes at   = real;
    ::free(real);
    for (; !at.isEmpty(); at = parent(at)) {
        if (same(at, folder))
            return true;
        if (at == "/")
            break;
    }
    return false;
}
QList<Bytes> Files::names(const Bytes& folder) {
    Fd f(::open(folder, FOLDER));
    if (f < 0)
        throw trouble(folder, errno);
    return namesIn(f, folder);
}

Trouble Files::trouble(const Bytes& path, int code) {
    const auto why = [code]() -> QString {
        switch (code) {
            case ENOSPC:
            case EDQUOT: return "The disk is full.";
            case EACCES:
            case EPERM: return "You do not have permission for this.";
            case EROFS: return "This disk can only be read.";
            case ENOENT: return "It is no longer there.";
            case EEXIST: return "Something with this name is already there.";
            case ENAMETOOLONG: return "The name is too long.";
            case EINVAL:
            case EILSEQ: return "This disk does not allow the name.";
            case EFBIG: return "It is too large for this disk.";
            case EBUSY: return "It is in use.";
            case EIO: return "The disk reports an error.";
            case ELOOP: return "The link leads in a circle.";
            default: return QString::fromLocal8Bit(std::strerror(code)) + ".";
        }
    }();
    return {shown(path) + ": " + why, code, code == ENOSPC || code == EDQUOT || code == EROFS};
}

// ---- what changes the disk --------------------------------------------------------------------------------------------
void Files::measure(const Bytes& path, Watch& watch) {
    watch.pass();
    struct stat s;
    if (!look(path, &s))
        return;
    ++watch.count;
    if (S_ISREG(s.st_mode))
        watch.total += s.st_size;
    if (!S_ISDIR(s.st_mode))
        return;
    try {
        for (const auto& child : names(path))
            measure(path + '/' + child, watch);
    } catch (const Trouble&) {}                                // it is told when its turn comes
}

void Files::rename(const Bytes& from, const Bytes& to) {
    // A disk for which Name and name are the same: there it is only a new spelling.
    if (same(from, to) && same(parent(from), parent(to)) && text(name(from)).compare(text(name(to)), Qt::CaseInsensitive) == 0) {
        if (::rename(from, to))
            throw trouble(from, errno);
        return;
    }
    int r = renameNew(from, to);
    if (r && (errno == EINVAL || errno == ENOSYS || errno == ENOTSUP)) { // an old disk that cannot promise it
        if (look(to))
            throw trouble(to, EEXIST);
        r = ::rename(from, to);
    }
    // A folder of ours that nobody may write to does not go to another folder, for ".." is written in it: it may for a moment.
    struct stat s;
    if (r && errno == EACCES && look(from, &s) && S_ISDIR(s.st_mode) && !(s.st_mode & S_IWUSR) && ::chmod(from, (s.st_mode & 07777) | S_IWUSR) == 0) {
        r              = renameNew(from, to);
        const int code = errno;
        ::chmod(r ? from : to, s.st_mode & 07777);
        errno = code;
    }
    if (r)
        throw trouble(errno == EEXIST ? to : from, errno);
}

void Files::makeFolders(const Bytes& path) {
    if (::mkdir(path, 0777) == 0 || errno == EEXIST)
        return;
    if (errno != ENOENT || path == "/")
        throw trouble(path, errno);
    makeFolders(parent(path));
    if (::mkdir(path, 0777) && errno != EEXIST)
        throw trouble(path, errno);
}

void Files::copy(const Bytes& from, const Bytes& to, Watch& watch, Log* log, const Ready& ready) {
    const Bytes where = parent(to);
    if (within(where, from))
        throw Trouble{shown(from) + " cannot be put into itself."};
    Fd source(::open(parent(from), FOLDER)), target(::open(where, FOLDER));
    if (source < 0 || target < 0)
        throw trouble(source < 0 ? parent(from) : where, errno);
    Unfinished part{where + '/' + hiddenName()};
    Copier(watch, log).entry(source, name(from), target, name(part.path), from);
    if (folder(part.path))
        flush(part.path);
    else if (Fd f(::open(part.path, O_RDONLY | O_NOFOLLOW | O_CLOEXEC)); f >= 0) // a link has nothing to write
        ::fsync(f);
    if (ready)
        ready();
    rename(part.path, to);
    part.path.clear();
}

void Files::carry(const Bytes& from, const Bytes& to, Watch& watch, const Ready& ready) {
    if (::access(parent(from), W_OK))
        throw trouble(from, errno);
    Log log;
    copy(from, to, watch, &log, ready);
    flush(parent(to));
    // Only what was copied goes, and only if nobody has changed it since. Folders come after what is in them.
    for (const auto& c : log) {
        struct stat s;
        if (!look(c.path, &s))
            continue;
        if (c.folder) {
            if (::rmdir(c.path) && errno != ENOTEMPTY && errno != EEXIST)
                watch.tell(trouble(c.path, errno));
        } else if (s.st_ino != c.inode || s.st_size != c.size || modified(s).tv_sec != c.changed.tv_sec || modified(s).tv_nsec != c.changed.tv_nsec)
            watch.tell({shown(c.path) + " was changed while it was moved. It is still in its old place, too."});
        else if (::unlink(c.path))
            watch.tell(trouble(c.path, errno));
    }
}

void Files::move(const Bytes& from, const Bytes& to, Watch& watch, const Ready& ready) {
    watch.pass();
    if (within(parent(to), from))
        throw Trouble{shown(from) + " cannot be put into itself."};
    struct stat a, b;
    if (!look(from, &a))
        throw trouble(from, errno);
    if (::stat(parent(to), &b))
        throw trouble(parent(to), errno);
    if (a.st_dev != b.st_dev)
        return carry(from, to, watch, ready);
    if (ready)
        ready();
    try {
        rename(from, to);
    } catch (const Trouble& t) {                               // the same disk, but mounted twice
        if (t.code != EXDEV)
            throw;
        carry(from, to, watch);
    }
}

void Files::remove(const Bytes& path, Watch& watch) {
    Fd          dir(::open(parent(path), FOLDER));
    struct stat s;
    if (dir < 0 || ::fstat(dir, &s))
        throw trouble(parent(path), errno);
    wipe(dir, name(path), path, s.st_dev, watch);
}

void Files::flush(const Bytes& folder) {
    if (Fd f(::open(folder, FOLDER)); f >= 0)
        syncAll(f);
}

Files::Unfinished::~Unfinished() {
    if (path.isEmpty() || !look(path))
        return;
    Watch alone;                                               // the user may have stopped the other one
    try { remove(path, alone); } catch (...) {}
}

// ---- attributes ------------------------------------------------------------------------------------------------------
Bytes Files::attribute(const Bytes& path, const char* name) {
    const auto size = getOf(path.constData(), name, nullptr, 0);
    Bytes      value(qMax<ssize_t>(size, 0), 0);
    value.resize(qMax<ssize_t>(0, value.isEmpty() ? 0 : getOf(path.constData(), name, value.data(), value.size())));
    return value;
}
bool Files::setAttribute(const Bytes& path, const char* name, const Bytes& value) {
    if (value.isEmpty())
        return attribute(path, name).isEmpty() || dropOf(path.constData(), name) == 0;
    return setOf(path.constData(), name, value) == 0;
}
