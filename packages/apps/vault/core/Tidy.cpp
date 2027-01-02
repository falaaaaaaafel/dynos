#include "Tidy.hpp"

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMimeDatabase>
#include <QSaveFile>
#include <QSet>
#include <QStandardPaths>
#include <algorithm>
#include <unistd.h>

using namespace Tidy;

namespace {
    // First the types that would count as something else by their beginning; the first line that fits is taken.
    struct Home { const char* folder; QStringList parts; };
    const QList<Home> HOMES = {
        {"Installers", {"x-msi", "portable-executable", "x-ms-dos-executable", "msdownload", "android.package", "x-apple-diskimage", "debian.binary-package", "x-deb", "x-rpm", "vnd.appimage", "x-iso9660", "cd-image", "raw-disk", "flatpak"}},
        {"Pictures", {"image/"}},
        {"Movies", {"video/"}},
        {"Music", {"audio/"}},
        {"Code", {"javascript", "json", "xml-dtd", "x-sh", "python", "x-perl", "ruby", "x-php", "sql", "toml", "yaml", "text/x-c", "text/x-java", "text/css", "text/x-rust", "text/x-go", "x-ipynb"}},
        {"Documents", {"application/pdf", "officedocument", "opendocument", "msword", "ms-excel", "ms-powerpoint", "application/rtf", "text/", "epub", "xhtml"}},
        {"Archives", {"zip", "compressed", "x-tar", "rar", "7z", "zstd", "x-xz", "x-cpio"}},
    };
    const QStringList PARTIAL = {".crdownload", ".part", ".partial", ".download", ".opdownload", ".aria2", ".tmp", ".!ut"};
}

QString Tidy::folderOf(const QString& mime) {
    for (const auto& home : HOMES)
        for (const auto& part : home.parts)
            if (mime.contains(part))
                return home.folder;
    return QStringLiteral("Other");
}
bool Tidy::partial(const QString& name) {
    return std::any_of(PARTIAL.begin(), PARTIAL.end(), [&](const QString& end) { return name.endsWith(end, Qt::CaseInsensitive); });
}

QList<Loose> Tidy::plan(const QString& downloads, By by, int days, const QDateTime& now) {
    QList<Loose>  all;
    QMimeDatabase types;
    const auto    names = Files::names(Files::bytes(downloads));
    const QSet<Files::Bytes> there(names.begin(), names.end());
    for (const auto& bytes : names) {
        struct stat s;
        const auto  name = Files::text(bytes), path = downloads + '/' + name;
        // Links stay too: what they mean may depend on where they are.
        if (name.startsWith('.') || partial(name) || !Files::look(Files::bytes(path), &s) || !S_ISREG(s.st_mode))
            continue;
        if (there.contains(bytes + ".part"))                   // Firefox keeps the place with an empty file
            continue;
        const auto changed = QDateTime::fromSecsSinceEpoch(std::max(s.st_mtim.tv_sec, s.st_ctim.tv_sec)); // moved in later than it was written
        const auto written = QDateTime::fromSecsSinceEpoch(s.st_mtim.tv_sec);
        if (changed.secsTo(now) < settles || changed.daysTo(now) < days)
            continue;
        const auto kind = folderOf(types.mimeTypeForFile(path, QMimeDatabase::MatchExtension).name());
        all << Loose{path, name, by == By::KindAndYear ? QString::number(written.date().year()) + '/' + kind : kind, s.st_size, written};
    }
    std::stable_sort(all.begin(), all.end(), [](const Loose& a, const Loose& b) { return a.folder < b.folder; });
    return all;
}

// ---- the record --------------------------------------------------------------------------------------------------------------
QString Record::usual() { return QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/dynos/vault-tidy.jsonl"; }

void Record::begin() {
    QDir().mkpath(QFileInfo(m_path).path());
    QFile::remove(m_path);
}
void Record::add(const Mark& mark) {
    QFile file(m_path);
    // Names are bytes, and JSON is text: so they are written as base64.
    const QJsonObject o{{"folder", mark.folder}, {"from", QString::fromLatin1(mark.a.toBase64())}, {"to", QString::fromLatin1(mark.b.toBase64())}};
    const auto        line = QJsonDocument(o).toJson(QJsonDocument::Compact) + '\n';
    if (!file.open(QIODevice::WriteOnly | QIODevice::Append) || file.write(line) != line.size() || !file.flush() || ::fdatasync(file.handle()))
        throw Trouble{"What is moved cannot be written down, so nothing more was moved.", 0, true};
    file.setPermissions(QFile::ReadOwner | QFile::WriteOwner);
}
QList<Mark> Record::marks() const {
    QList<Mark> all;
    QFile       file(m_path);
    if (!file.open(QIODevice::ReadOnly))
        return all;
    for (const auto& line : file.readAll().split('\n')) {
        const auto o = QJsonDocument::fromJson(line).object(); // the last one may be half a line
        const Mark mark{o["folder"].toBool(), Files::Bytes::fromBase64(o["from"].toString().toLatin1()), Files::Bytes::fromBase64(o["to"].toString().toLatin1())};
        // It can go back while it is where it was put, and nothing has taken its old place.
        if (mark.b.startsWith('/') && Files::look(mark.b) && (mark.folder || (mark.a.startsWith('/') && !Files::look(mark.a))))
            all << mark;
    }
    return all;
}
void Record::keep(const QList<Mark>& marks) {
    begin();
    for (const auto& mark : marks)
        add(mark);
}
