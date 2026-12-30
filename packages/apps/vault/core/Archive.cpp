#include "Archive.hpp"
#include "Names.hpp"
#include "Tools.hpp"

#include <QMap>
#include <cerrno>
#include <unistd.h>

namespace {
    const QMap<QString, QStringList> FORMATS = {
        {"zip", {"--format=zip"}},
        {"7z", {"--format=7zip"}},
        {"tar.gz", {"--format=pax", "--gzip"}},
        {"tar.zst", {"--format=pax", "--zstd"}},
    };
    const QStringList READABLE = {
        "application/zip", "application/x-7z-compressed", "application/x-tar", "application/x-compressed-tar", "application/x-bzip-compressed-tar", "application/x-bzip2-compressed-tar",
        "application/x-xz-compressed-tar", "application/x-zstd-compressed-tar", "application/x-lzma-compressed-tar", "application/vnd.rar", "application/x-rar", "application/java-archive",
        "application/x-cpio", "application/x-cd-image", "application/vnd.efi.iso", "application/x-iso9660-image", "application/vnd.debian.binary-package", "application/x-deb", "application/x-rpm", "application/x-xar",
    };

    Files::Bytes placeFor(const Files::Bytes& into, const QString& name, bool folder) {
        return into + '/' + Files::bytes(Names::free(name, folder, [&](const QString& at) { return Files::look(into + '/' + Files::bytes(at)); }));
    }
}

QStringList Archive::formats() { return {"zip", "7z", "tar.gz", "tar.zst"}; }
bool Archive::is(const QString& mime) { return READABLE.contains(mime); }
QStringList Archive::flags(const QString& format) { return FORMATS.value(format); }

Archive::Bytes Archive::compress(const QList<Bytes>& what, const Bytes& into, const QString& name, const QString& format, Watch& watch) {
    if (what.isEmpty() || !FORMATS.contains(format))
        throw Trouble{"This cannot be compressed."};
    if (const auto why = Names::wrong(name); !why.isEmpty())
        throw Trouble{why};
    // The folder that holds all of them; what comes from a search can be spread out.
    Bytes top = Files::parent(what.first());
    for (const auto& path : what)
        while (top != "/" && !path.startsWith(top + '/'))
            top = Files::parent(top);
    // The names go in on a list that is divided by zeros: so they may begin with "-" or "@" and hold a line break.
    Bytes list;
    for (const auto& path : what) {
        list += path.mid(top == "/" ? 1 : top.size() + 1) + '\0';
        Files::measure(path, watch);
    }
    watch.total = 0;                                           // it tells which file it is at, not how many bytes
    Files::Unfinished part{into + '/' + Files::hiddenName()};
    Tools::run({"bsdtar", QStringList{"-c", "-v", "-f", Files::text(part.path)} + flags(format) + QStringList{"-C", Files::text(top), "--null", "-T", "-"}, list}, watch, [&](const QByteArray&) { ++watch.items; });
    const auto to = placeFor(into, name + '.' + format, false);
    Files::rename(part.path, to);
    part.path.clear();
    return to;
}

Archive::Bytes Archive::extract(const Bytes& archive, const Bytes& into, Watch& watch) {
    Files::Unfinished part{into + '/' + Files::hiddenName()};
    if (::mkdir(part.path, 0777))
        throw Files::trouble(into, errno);
    // bsdtar itself refuses names with "..", names from the root, and ways through a link.
    Tools::run({"bsdtar", {"-x", "-f", Files::text(archive), "-C", Files::text(part.path)}}, watch);
    const auto inside = Files::names(part.path);
    const auto name   = Files::text(Files::name(archive));
    if (inside.isEmpty())
        throw Trouble{QStringLiteral("“%1” is empty.").arg(name)};
    const bool one = inside.size() == 1;
    const auto from = one ? part.path + '/' + inside.first() : part.path;
    const auto to   = placeFor(into, one ? Files::text(inside.first()) : name.left(Names::ending(name)), !one || Files::folder(from));
    Files::rename(from, to);
    if (!one)
        part.path.clear();
    return to;
}

QStringList Archive::contents(const Bytes& archive, Watch& watch) {
    return QString::fromUtf8(Tools::run({"bsdtar", {"-t", "-f", Files::text(archive)}}, watch)).split('\n', Qt::SkipEmptyParts);
}
