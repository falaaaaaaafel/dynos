#include "Entry.hpp"
#include "../core/Disk.hpp"
#include "../core/Files.hpp"
#include "../core/Names.hpp"
#include "../core/Tags.hpp"
#include "Thumbs.hpp"

#include <QFile>
#include <QLocale>
#include <QMimeDatabase>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadStorage>
#include <cerrno>

namespace {
    struct Group { const char *id, *name; };
    constexpr Group GROUPS[] = {{"folder", "Folders"}, {"app", "Applications"}, {"document", "Documents"}, {"pdf", "PDF Documents"}, {"table", "Tables"}, {"slides", "Presentations"}, {"image", "Images"}, {"video", "Videos"},
                                {"sound", "Sound"}, {"text", "Text"}, {"code", "Source Code"}, {"archive", "Archives"}, {"font", "Fonts"}, {"disk", "Disk Images"}, {"other", "Other"}};

    // Whether a name without any dot can say something (Makefile, README). The database builds its patterns anew for every name that it is asked for,
    // which was three quarters of the time that a large folder of such files took.
    bool telling(const QString& name) {
        static const QRegularExpression any = [] {
            QStringList all;
            for (const auto& path : QStandardPaths::locateAll(QStandardPaths::GenericDataLocation, "mime/globs2")) {
                QFile f(path);
                if (!f.open(QIODevice::ReadOnly))
                    return QRegularExpression();               // it matches everything
                for (const auto& line : f.readAll().split('\n'))
                    if (const auto glob = QString::fromUtf8(line.split(':').value(2)); !line.startsWith('#') && !glob.isEmpty() && (!glob.contains('.') || glob.contains('[')))
                        all << QRegularExpression::wildcardToRegularExpression(glob);
            }
            return QRegularExpression(all.join('|'), QRegularExpression::CaseInsensitiveOption);
        }();
        return name.contains('.') || any.match(name).hasMatch();
    }

    // Most files are known by their ending, and asking once for each ending is enough.
    QString typeOf(const QString& name, const QString& path, bool regular, qint64 size) {
        static QThreadStorage<QHash<QString, QString>> known;
        QMimeDatabase db;
        const auto    end = name.mid(Names::ending(name)).toLower();
        auto&         all = known.localData();
        QString       type = !end.isEmpty() ? all.value(end) : telling(name) ? db.mimeTypeForFile(name, QMimeDatabase::MatchExtension).name() : QStringLiteral("application/octet-stream");
        if (type.isEmpty())
            type = all[end] = db.mimeTypeForFile("a" + end, QMimeDatabase::MatchExtension).name();
        // Only a file without a telling name is opened, and never one that could block.
        return type == "application/octet-stream" && regular && size > 0 ? db.mimeTypeForFile(path, QMimeDatabase::MatchContent).name() : type;
    }

    std::optional<Entry> make(int dir, const Files::Bytes& name, const QString& folder) {
        struct stat s;
        if (::fstatat(dir, name, &s, AT_SYMLINK_NOFOLLOW))
            return {};                                         // gone in the meantime
        Entry e;
        e.name     = Files::text(name);
        e.path     = (folder == "/" ? "" : folder) + '/' + e.name;
        e.hidden   = name.startsWith('.');
        e.link     = S_ISLNK(s.st_mode);
        e.created  = Disk::born(dir, name, s);
        e.modified = Disk::modified(s).tv_sec;
        if (e.link && ::fstatat(dir, name, &s, 0))
            e.broken = true;
        // An app of macOS is a folder that is to be seen as one thing (dynos-app opens it).
        const bool bundle = S_ISDIR(s.st_mode) && e.name.endsWith(".app", Qt::CaseInsensitive) && ::faccessat(dir, Files::Bytes(name + "/Contents/Info.plist").constData(), F_OK, 0) == 0;
        e.folder   = S_ISDIR(s.st_mode) && !bundle;
        e.size     = e.folder || bundle || e.broken ? 0 : s.st_size;
        e.mime     = bundle ? "application/x-apple-app" : e.folder ? "inode/directory" : e.broken ? "inode/symlink" : typeOf(e.name, e.path, S_ISREG(s.st_mode), s.st_size);
        e.group    = Entries::groupOf(e.mime);
        e.key      = Names::sortKey(e.name);
        e.tags     = Tags::of(e.path);
        e.writable = ::faccessat(dir, name, W_OK, 0) == 0;
        return e;
    }
}

QString Entries::groupOf(const QString& mime) {
    static const QStringList tables{"csv", "spreadsheet", "excel", "calc"}, slides{"presentation", "powerpoint", "impress"}, documents{"wordprocessing", "opendocument.text", "msword", "epub", "rtf"},
        archives{"zip", "compressed", "x-tar", "rar", "7z", "java-archive", "zstd", "x-xz", "x-cpio", "debian", "x-rpm", "x-deb"}, disks{"cd-image", "iso9660", "raw-disk", "diskimage", "efi.iso"}, apps{"x-desktop", "x-executable", "x-sharedlib", "vnd.appimage", "x-pie-executable", "portable-executable", "x-msi", "x-ms-shortcut", "android", "x-apple-"},
        codes{"javascript", "json", "xml", "x-sh", "python", "x-perl", "x-ruby", "x-php", "sql", "toml", "yaml"}, plain{"text/plain", "text/markdown", "text/x-web-markdown", "text/x-log", "text/x-readme"};
    const auto any = [&](const QStringList& parts) { return std::any_of(parts.begin(), parts.end(), [&](const QString& p) { return mime.contains(p); }); };
    if (mime == "inode/directory") return "folder";
    if (mime.startsWith("image/")) return "image";
    if (mime.startsWith("video/")) return "video";
    if (mime.startsWith("audio/")) return "sound";
    if (mime.startsWith("font/") || mime.contains("x-font")) return "font";
    if (mime == "application/pdf") return "pdf";
    if (plain.contains(mime)) return "text";
    if (any(tables)) return "table";
    if (any(slides)) return "slides";
    if (any(documents)) return "document";
    if (any(disks)) return "disk";
    if (any(apps)) return "app";
    if (any(codes) || mime.startsWith("text/")) return "code";
    if (any(archives)) return "archive";
    return "other";
}
QString Entries::groupName(const QString& group) {
    for (const auto& g : GROUPS)
        if (group == g.id)
            return g.name;
    return {};
}
QStringList Entries::groups() {
    QStringList all;
    for (const auto& g : GROUPS)
        all << g.id;
    return all;
}

QList<Entry> Entries::in(const QString& folder) {
    const auto path = Files::bytes(folder);
    const auto names = Files::names(path);                     // says why if it cannot
    const int  dir   = ::open(path, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0)
        throw Files::trouble(path, errno);
    QList<Entry> all;
    all.reserve(names.size());
    for (const auto& name : names)
        if (auto e = make(dir, name, folder))
            all << *std::move(e);
    ::close(dir);
    return all;
}
std::optional<Entry> Entries::of(const QString& path) {
    if (path == "/")
        return Entry{"/", "/", "inode/directory", {}, "folder", {}, {}, 0, 0, 0, true, false, false, false, false};
    const auto clean = Files::bytes(path);
    const int  dir   = ::open(Files::parent(clean), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (dir < 0)
        return {};
    auto e = make(dir, Files::name(clean), Files::text(Files::parent(clean)));
    ::close(dir);
    return e;
}

QVariantMap Entry::map() const {
    QVariantList dots;
    for (const auto& tag : tags)
        dots << Tags::colour(tag);
    return {{"name", name}, {"path", path}, {"mime", mime}, {"group", group}, {"where", where}, {"tags", tags}, {"dots", dots}, {"size", size}, {"modified", modified}, {"folder", folder}, {"link", link}, {"broken", broken}, {"hidden", hidden}, {"writable", writable},
            {"sizeText", folder || broken ? QStringLiteral("–") : Say::size(size)}, {"dateText", Say::date(modified)}, {"createdText", Say::date(created)}, {"kindText", Say::kind(*this)}, {"picture", Thumbs::url("small", path, mime, modified)}};
}

// ---- how things are written --------------------------------------------------------------------------------------------
QString Say::size(qint64 bytes) {
    if (bytes < 1000)
        return bytes == 1 ? QStringLiteral("1 byte") : QStringLiteral("%1 bytes").arg(bytes);
    static const QRegularExpression zeros("\\.0+ ");           // "8 GB", not "8.00 GB"
    return QLocale(QLocale::English).formattedDataSize(bytes, bytes < 1000000 ? 0 : bytes < 1000000000 ? 1 : 2, QLocale::DataSizeSIFormat).replace(zeros, " ");
}
QString Say::date(qint64 seconds) {
    if (!seconds)
        return QStringLiteral("–");
    const auto at = QDateTime::fromSecsSinceEpoch(seconds);
    const auto time = at.toString("HH:mm");
    switch (at.date().daysTo(QDate::currentDate())) {
        case 0: return "Today at " + time;
        case 1: return "Yesterday at " + time;
        default: return QLocale(QLocale::English).toString(at, "d MMM yyyy") + " at " + time;
    }
}
QString Say::count(qint64 n, const QString& one) { return QLocale(QLocale::English).toString(n) + ' ' + one + (n == 1 ? "" : "s"); }
QString Say::kind(const Entry& e) {
    if (e.broken)
        return "Broken link";
    static QThreadStorage<QHash<QString, QString>> known;
    auto& text = known.localData()[e.mime];
    if (text.isEmpty()) {
        text = e.folder ? QStringLiteral("Folder") : e.mime == "application/x-apple-app" ? QStringLiteral("Mac app") : QMimeDatabase().mimeTypeForName(e.mime).comment();
        if (text.isEmpty() || text == e.mime)                  // the database has no words for it
            text = e.group == "other" ? QStringLiteral("File") : Entries::groupName(e.group).chopped(Entries::groupName(e.group).endsWith('s') ? 1 : 0);
        text[0] = text[0].toUpper();
    }
    return e.link ? text + " (link)" : text;
}
