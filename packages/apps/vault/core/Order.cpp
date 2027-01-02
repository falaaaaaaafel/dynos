#include "Order.hpp"
#include "Archive.hpp"
#include "Convert.hpp"
#include "Files.hpp"
#include "Names.hpp"
#include "Tags.hpp"
#include "Tidy.hpp"
#include "Trash.hpp"

#include <QDir>
#include <QHash>
#include <QLocale>
#include <QSet>
#include <QStorageInfo>
#include <cerrno>
#include <fcntl.h>
#include <optional>
#include <unistd.h>

using Files::Bytes;

namespace {
    class Work {
      public:
        Work(const Order& order, Watch& watch) : m_order(order), m_watch(watch), m_what(outermost(order.what)), m_into(Files::bytes(order.into)) {
            m_watch.tell = [this](const Trouble& t) { m_out.troubles << t.what; };
        }

        Outcome run() {
            try {
                work();
            } catch (const Stopped&) {
                m_out.stopped = true;
            } catch (const Trouble& t) {
                m_watch.tell(t);
            }
            m_watch.tell = [](const Trouble&) {};
            m_out.made.removeIf([](const QString& path) { return !Files::look(Files::bytes(path)); });
            return m_out;
        }

      private:
        void work() {
            switch (m_order.verb) {
                case Order::Copy:
                case Order::Move:
                case Order::Duplicate: return carry();
                case Order::Link: return each([this](const Bytes& path) { link(path); });
                case Order::NewFolder: return newFolder();
                case Order::NewFile: return newFile();
                case Order::Rename: return rename();
                case Order::Trash: return each([this](const Bytes& path) { guard(path); trash(path); });
                case Order::Restore: return each([this](const Bytes& held) { restore(held); });
                case Order::Delete: return erase();
                case Order::EmptyTrash:
                    for (const auto& item : Trash::all())
                        Files::measure(item.held, m_watch);
                    return Trash::empty(m_watch);
                case Order::Compress: return made(Archive::compress(m_what, m_into, m_order.names.value(0), m_order.how["format"].toString(), m_watch));
                case Order::Extract: return each([this](const Bytes& path) { made(Archive::extract(path, m_into.isEmpty() ? Files::parent(path) : m_into, m_watch)); });
                case Order::Convert:
                    if (m_order.how["to"] == "one.pdf")
                        return made(Convert::bind(m_what, m_into, m_watch));
                    return each([this](const Bytes& path) { for (const auto& file : Convert::run(path, m_into, m_order.how, m_watch)) made(file); });
                case Order::Tag: return each([this](const Bytes& path) { tag(path); });
                case Order::Allow: return each([this](const Bytes& path) { allow(path, m_order.how["mode"].toInt()); });
                case Order::Tidy: return tidy();
                case Order::Untidy: return untidy();
                case Order::Reverse: return reverse();
            }
        }

        // One after the other; what goes wrong with one does not stop the others.
        template <class Act> void each(const Act& act) {
            m_watch.count = m_what.size();
            for (const auto& path : m_what)
                attempt(path, [&] { act(path); ++m_watch.items; });
        }
        template <class Act> void attempt(const Bytes& path, const Act& act) {
            m_watch.pass();
            m_watch.at(Files::text(Files::name(path)));
            try {
                act();
            } catch (const Trouble& t) {
                if (t.final)
                    throw;
                m_watch.tell(t);
            }
        }
        void made(const Bytes& path) {
            m_out.steps << Step{Step::Made, {}, path, {}, {}};
            m_out.made << Files::text(path);
        }

        // Of a folder and something in it only the folder counts.
        static QList<Bytes> outermost(const QStringList& paths) {
            QList<Bytes> all, out;
            QSet<Bytes>  named, done;
            for (const auto& p : paths)
                named << all.emplaceBack(Files::bytes(QDir::cleanPath(p)));
            for (const auto& p : all) {
                bool inside = false;
                for (auto end = p.lastIndexOf('/'); end > 0 && !inside; end = p.lastIndexOf('/', end - 1))
                    inside = named.contains(p.first(end));
                if (!inside && !done.contains(p)) {
                    done << p;
                    out << p;
                }
            }
            return out;
        }
        static void guard(const Bytes& path) {                 // some folders are not for the taking
            if (Files::within(Files::bytes(QDir::homePath()), path))
                throw Trouble{QStringLiteral("“%1” holds your home folder.").arg(Files::text(Files::name(path)))};
        }

        // ---- copy and move -------------------------------------------------------------------------------------
        void carry() {
            const bool   move = m_order.verb == Order::Move, twice = m_order.verb == Order::Duplicate;
            struct stat  target, s;
            if (!twice && ::stat(m_into, &target))
                throw Files::trouble(m_into, errno);
            bool other = false;                                // something comes from another disk, and needs room on this one
            for (const auto& path : m_what) {
                if (move)
                    guard(path);
                const bool here = !twice && Files::look(path, &s) && s.st_dev == target.st_dev;
                other |= !here && !twice;
                if (move && here)
                    ++m_watch.count;
                else
                    Files::measure(path, m_watch);
            }
            if (const auto room = QStorageInfo(m_order.into).bytesAvailable(); other && room >= 0 && m_watch.total > room)
                throw Trouble{QStringLiteral("There is not enough room: %1 are needed and %2 are free.").arg(QLocale::c().formattedDataSize(m_watch.total, 1, QLocale::DataSizeSIFormat), QLocale::c().formattedDataSize(room, 1, QLocale::DataSizeSIFormat)), ENOSPC, true};
            for (const auto& path : m_what)
                attempt(path, [&] {
                    if (const auto to = place(path, (twice ? Files::parent(path) : m_into) + '/' + Files::name(path), move); !to.isEmpty())
                        m_out.made << Files::text(to);
                    if (!m_watch.total)                        // nothing but renaming
                        ++m_watch.items;
                });
        }

        // Puts `from` where it should be called `to`, and asks if something is there. Returns where it is; empty if skipped.
        Bytes place(const Bytes& from, Bytes to, bool move, bool merging = true) {
            m_watch.pass();
            struct stat a, b;
            if (!Files::look(from, &a))
                throw Files::trouble(from, errno);
            const bool folder = S_ISDIR(a.st_mode);
            const auto taken  = [&](const QString& name) { return Files::look(Files::parent(to) + '/' + Files::bytes(name)); };
            const auto beside = [&](const QString& name) { return Files::parent(to) + '/' + Files::bytes(name); };
            bool       replace = false;
            if (Files::look(to, &b)) {
                const auto name = Files::text(Files::name(to));
                if (Files::same(from, to) && Files::same(Files::parent(from), Files::parent(to))) {
                    if (move)
                        return {};                             // it is there already
                    to = beside(Names::copyOf(name, folder, taken));
                } else {
                    const bool both = merging && folder && S_ISDIR(b.st_mode);
                    switch (choose({Files::text(from), Files::text(to), merging && folder, S_ISDIR(b.st_mode)}, both)) {
                        case Answer::Stop: throw Stopped{};
                        case Answer::Skip: return {};
                        case Answer::KeepBoth: to = beside(Names::free(name, folder, taken)); break;
                        case Answer::Merge: merge(from, to, move); return to;
                        case Answer::Replace:
                            if (Files::within(from, to))
                                throw Trouble{QStringLiteral("“%1” is inside the folder that it would replace.").arg(name)};
                            replace = true;
                    }
                }
            }
            const bool freed = move && binned(from);           // out of the Trash, which has a note about it
            Bytes      held;                                   // what was there goes to the Trash, at the last moment
            const auto clear = [&] { if (replace) held = Trash::put(to, m_watch); };
            try {
                if (move)
                    Files::move(from, to, m_watch, clear);
                else
                    Files::copy(from, to, m_watch, nullptr, clear);
                if (freed)
                    Trash::forget(from);
            } catch (...) {
                if (!held.isEmpty())
                    bringBack(held, to);
                throw;
            }
            if (!held.isEmpty())
                m_out.steps << Step{Step::Trashed, to, held, {}, {}};
            // What came out of the Trash goes there again when this is undone, with a new note.
            m_out.steps << (move && !freed ? Step{Step::Moved, from, to, {}, {}} : Step{Step::Made, {}, to, {}, {}});
            return to;
        }
        void merge(const Bytes& from, const Bytes& to, bool move) {
            for (const auto& name : Files::names(from))
                attempt(from + '/' + name, [&] { place(from + '/' + name, to + '/' + name, move); });
            if (move)
                drop(from);                                    // what was skipped keeps its folder
        }
        bool drop(const Bytes& folder) {                       // an empty one is no loss, if one knows how it was
            struct stat s;
            const auto  tags = Tags::of(Files::text(folder));
            if (!Files::look(folder, &s) || !S_ISDIR(s.st_mode) || ::rmdir(folder))
                return false;
            m_out.steps << Step{Step::Dropped, folder, {}, tags, int(s.st_mode & 07777)};
            return true;
        }
        Answer choose(const Clash& clash, bool folders) {
            auto& known = folders ? m_folders : m_files;
            if (known)
                return *known;
            const auto reply = m_watch.ask(clash);
            if (reply.forAll)
                known = reply.answer;
            // Only two folders can be merged.
            return reply.answer == Answer::Merge && !folders ? Answer::Skip : reply.answer;
        }

        // ---- Trash ---------------------------------------------------------------------------------------------
        void trash(const Bytes& path) { m_out.steps << Step{Step::Trashed, path, Trash::put(path, m_watch), {}, {}}; }
        static void bringBack(const Bytes& held, const Bytes& to) {
            Watch alone;                                       // even if the user has stopped the rest
            Files::move(held, to, alone);
            Trash::forget(held);
        }
        void restore(const Bytes& held) {
            const auto origin = Trash::item(held).origin;
            if (origin.isEmpty())
                throw Trouble{QStringLiteral("Nobody knows where “%1” was. Drag it to a folder instead.").arg(Files::text(Files::name(held)))};
            const auto to = Files::bytes(origin);
            Files::makeFolders(Files::parent(to));
            if (const auto now = place(held, to, true, false); !now.isEmpty())
                m_out.made << Files::text(now);
        }
        static bool binned(const Bytes& path) { return Files::name(Files::parent(path)) == "files" && Trash::folders().contains(Files::parent(Files::parent(path))); }
        void erase() {
            for (const auto& path : m_what) {
                guard(path);
                Files::measure(path, m_watch);
            }
            for (const auto& path : m_what)
                attempt(path, [&] {
                    Files::remove(path, m_watch);
                    if (!Files::look(path) && binned(path))
                        Trash::forget(path);
                });
        }

        // ---- new things and new names --------------------------------------------------------------------------
        Bytes freeIn(const Bytes& folder, const QString& name, bool isFolder) {
            if (const auto why = Names::wrong(name); !why.isEmpty())
                throw Trouble{why};
            return folder + '/' + Files::bytes(Names::free(name, isFolder, [&](const QString& at) { return Files::look(folder + '/' + Files::bytes(at)); }));
        }
        void newFolder() {
            const auto to = freeIn(m_into, m_order.names.value(0), true);
            if (::mkdir(to, 0777))
                throw Files::trouble(to, errno);
            made(to);
            for (const auto& path : m_what)                    // "New Folder with Selection"
                attempt(path, [&] { guard(path); place(path, to + '/' + Files::name(path), true); });
        }
        void newFile() {
            const auto to = freeIn(m_into, m_order.names.value(0), false);
            if (!m_what.isEmpty())
                Files::copy(m_what.first(), to, m_watch);
            else {
                const int f = ::open(to, O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0666);
                if (f < 0 || ::close(f))
                    throw Files::trouble(to, errno);
            }
            made(to);
        }
        void link(const Bytes& path) {
            const auto to = freeIn(m_into, Files::text(Files::name(path)) + " link", true);
            if (::symlink(path, to))
                throw errno == EPERM || errno == ENOTSUP ? Trouble{"This disk cannot hold links."} : Files::trouble(to, errno);
            made(to);
        }
        // Names may be passed on (1 → 2 while 2 → 3): who gets a free name goes first. In a circle one steps aside.
        void rename() {
            QHash<Bytes, Bytes> left;                          // where it is → where it goes
            QHash<Bytes, Bytes> origin;                        // who stepped aside, and from where
            for (qsizetype i = 0; i < m_order.what.size() && i < m_order.names.size(); ++i) {
                const auto from = Files::bytes(QDir::cleanPath(m_order.what[i]));
                if (const auto why = Names::wrong(m_order.names[i]); !why.isEmpty())
                    throw Trouble{why};
                const auto to = Files::parent(from) + '/' + Files::bytes(m_order.names[i]);
                if (to != from)
                    left[from] = to;
            }
            m_watch.count = left.size();
            while (!left.isEmpty()) {
                auto at = left.begin();
                while (at != left.end() && left.contains(at.value()) && at.value() != at.key())
                    ++at;
                if (at == left.end()) {
                    const auto from = left.begin().key(), to = left.begin().value(), aside = Files::parent(from) + '/' + Files::hiddenName();
                    Files::rename(from, aside);
                    m_out.steps << Step{Step::Moved, from, aside, {}, {}};
                    left.remove(from);
                    left[aside]   = to;
                    origin[aside] = from;
                    continue;
                }
                const auto from = at.key(), to = at.value(), was = origin.value(from, from);
                left.erase(at);
                try {
                    Files::rename(from, to);
                    m_out.steps << Step{Step::Moved, from, to, {}, {}};
                    m_out.made << Files::text(to);
                } catch (const Trouble& t) {
                    if (was != from && !Files::look(was)) {    // nobody is left under a hidden name
                        Files::rename(from, was);
                        m_out.steps << Step{Step::Moved, from, was, {}, {}};
                    }
                    m_watch.tell(t);
                }
                ++m_watch.items;
            }
        }

        // ---- tags and permissions ------------------------------------------------------------------------------
        void tag(const Bytes& path) {
            const auto  before = Tags::of(Files::text(path));
            QStringList after  = m_order.how.contains("set") ? m_order.how["set"].toStringList() : before;
            after.removeAll(m_order.how["drop"].toString());
            if (const auto more = m_order.how["add"].toString(); !more.isEmpty() && !after.contains(more))
                after << more;
            tag(path, before, after);
        }
        void tag(const Bytes& path, const QStringList& before, const QStringList& after) {
            if (before == after)
                return;
            if (const auto why = Tags::set(Files::text(path), after); !why.isEmpty())
                throw Trouble{why};
            m_out.steps << Step{Step::Tagged, path, {}, before, after};
        }
        void allow(const Bytes& path, int mode) {
            struct stat s;
            if (!Files::look(path, &s))
                throw Files::trouble(path, errno);
            if (S_ISLNK(s.st_mode))
                throw Trouble{"A link has no permissions of its own."};
            if (::chmod(path, mode & 07777))
                throw Files::trouble(path, errno);
            m_out.steps << Step{Step::Allowed, path, {}, int(s.st_mode & 07777), mode & 07777};
        }

        // ---- tidying the Downloads -----------------------------------------------------------------------------
        // `what` and `names` are the files and their folders as the sheet has shown them: what came since then stays.
        void tidy() {
            ::Tidy::Record record(m_order.how.value("record", ::Tidy::Record::usual()).toString());
            m_watch.count = int(m_order.what.size());
            record.begin();
            const auto found = [&](const Bytes& folder) {
                if (Files::look(folder))
                    return;
                record.add({true, {}, folder});
                if (::mkdir(folder, 0777))
                    throw Files::trouble(folder, errno);
                m_out.steps << Step{Step::Founded, {}, folder, {}, {}};
            };
            for (qsizetype i = 0; i < m_order.what.size() && i < m_order.names.size(); ++i) {
                const auto from = Files::bytes(m_order.what[i]);
                attempt(from, [&] {
                    auto folder = m_into;
                    for (const auto& part : m_order.names[i].split('/', Qt::SkipEmptyParts)) {
                        if (const auto why = Names::wrong(part); !why.isEmpty())
                            throw Trouble{why};
                        found(folder += '/' + Files::bytes(part));
                    }
                    const auto to = freeIn(folder, Files::text(Files::name(from)), false);
                    record.add({false, from, to});
                    Files::rename(from, to);                   // never over something else
                    m_out.steps << Step{Step::Moved, from, to, {}, {}};
                    m_out.made << Files::text(to);
                    ++m_watch.items;
                });
            }
        }
        void untidy() {
            ::Tidy::Record record(m_order.how.value("record", ::Tidy::Record::usual()).toString());
            const auto     marks = record.marks();
            QList<::Tidy::Mark> left;
            m_watch.count = int(marks.size());
            for (auto m = marks.crbegin(); m != marks.crend(); ++m) {
                const auto was = m_out.troubles.size();
                attempt(m->b, [&] {
                    if (m->folder)
                        drop(m->b);                            // one that holds something else now stays
                    else {
                        Files::makeFolders(Files::parent(m->a));
                        Files::rename(m->b, m->a);
                        m_out.steps << Step{Step::Moved, m->b, m->a, {}, {}};
                        m_out.made << Files::text(m->a);
                    }
                    ++m_watch.items;
                });
                if (m_out.troubles.size() > was)
                    left.prepend(*m);
            }
            record.keep(left);
        }

        // ---- undo and redo -------------------------------------------------------------------------------------
        void reverse() {
            m_watch.count = m_order.steps.size();
            for (auto s = m_order.steps.crbegin(); s != m_order.steps.crend(); ++s)
                attempt(s->a.isEmpty() ? s->b : s->a, [&] { back(*s); ++m_watch.items; });
        }
        void back(const Step& s) {
            switch (s.kind) {
                case Step::Moved:
                    Files::makeFolders(Files::parent(s.a));
                    Files::move(s.b, s.a, m_watch);
                    m_out.steps << Step{Step::Moved, s.b, s.a, {}, {}};
                    m_out.made << Files::text(s.a);
                    return;
                case Step::Made:
                    if (!drop(s.b))
                        trash(s.b);
                    return;
                case Step::Trashed:
                    Files::makeFolders(Files::parent(s.a));
                    Files::move(s.b, s.a, m_watch);
                    Trash::forget(s.b);
                    return made(s.a);
                case Step::Dropped:
                    if (::mkdir(s.a, 0777))
                        throw Files::trouble(s.a, errno);
                    ::chmod(s.a, s.after.toInt());
                    Tags::set(Files::text(s.a), s.before.toStringList());
                    return made(s.a);
                case Step::Founded:
                    drop(s.b);
                    return;
                case Step::Tagged: return tag(s.a, s.after.toStringList(), s.before.toStringList());
                case Step::Allowed: return allow(s.a, s.before.toInt());
            }
        }

        const Order&          m_order;
        Watch&                m_watch;
        const QList<Bytes>    m_what;
        const Bytes           m_into;
        Outcome               m_out;
        std::optional<Answer> m_files, m_folders;              // answered "for all"
    };
}

bool Order::quick() const { return verb != Copy && verb != Move && verb != Duplicate && verb != EmptyTrash && verb != Delete && verb != Compress && verb != Extract && verb != Convert && verb != Tidy && verb != Untidy; }

Outcome carryOut(const Order& order, Watch& watch) { return Work(order, watch).run(); }
