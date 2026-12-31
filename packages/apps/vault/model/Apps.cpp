#include "Apps.hpp"
#include "../core/Homes.hpp"
#include "../core/Tools.hpp"

#include <QDirIterator>
#include <QFile>
#include <QMimeDatabase>
#include <QProcess>
#include <QVariantMap>

namespace {
    using Section = QMap<QString, QString>;
    // One section of a file like *.desktop or mimeapps.list; QSettings would take the semicolons for comments.
    Section section(const QString& path, const QString& name) {
        Section all;
        QFile   f(path);
        if (!f.open(QIODevice::ReadOnly))
            return all;
        bool here = false;
        for (const auto& line : QString::fromUtf8(f.readAll()).split('\n')) {
            if (line.startsWith('['))
                here = line.trimmed() == '[' + name + ']';
            else if (const auto is = line.indexOf('='); here && is > 0 && !all.contains(line.left(is).trimmed()))
                all[line.left(is).trimmed()] = line.mid(is + 1).trimmed();
        }
        return all;
    }
    QString fileOf(const QString& id) {
        for (const auto& folder : Homes::dataFolders())
            if (const auto path = folder + "/applications/" + id; QFile::exists(path))
                return path;
        return {};
    }
    QStringList lists() {                                      // what the user has set counts before what the system has
        QStringList all{Homes::config() + "/mimeapps.list", "/etc/xdg/mimeapps.list"};
        for (const auto& folder : Homes::dataFolders())
            all << folder + "/applications/mimeapps.list";
        return all;
    }
    QStringList with(const QString& mime) {                    // the type and what it is a kind of
        QStringList types{mime};
        types += QMimeDatabase().mimeTypeForName(mime).allAncestors();
        types.removeAll("application/octet-stream");           // else every app that opens "anything" opens this
        return types;
    }
}

QString Apps::standard(const QString& mime) {
    for (const auto& type : with(mime))
        for (const auto& list : lists())
            for (const auto& id : section(list, "Default Applications").value(type).split(';', Qt::SkipEmptyParts))
                if (!fileOf(id).isEmpty())
                    return id;
    const auto all = forType(mime);
    return all.isEmpty() ? QString() : all.first().toMap()["id"].toString();
}

QVariantList Apps::forType(const QString& mime) {
    const auto  types = with(mime);
    QStringList order, never;
    for (const auto& type : types)
        for (const auto& list : lists()) {
            never += section(list, "Removed Associations").value(type).split(';', Qt::SkipEmptyParts);
            order += section(list, "Default Applications").value(type).split(';', Qt::SkipEmptyParts);
        }
    const QString standard = [&] {
        for (const auto& id : order)
            if (!fileOf(id).isEmpty())
                return id;
        return QString();
    }();
    for (const auto& type : types)
        for (const auto& list : lists())
            order += section(list, "Added Associations").value(type).split(';', Qt::SkipEmptyParts);
    QStringList also;
    for (const auto& folder : Homes::dataFolders())
        for (QDirIterator it(folder + "/applications", {"*.desktop"}, QDir::Files, QDirIterator::Subdirectories); it.hasNext();) {
            const auto id  = it.next().mid(folder.size() + 14).replace('/', '-');
            const auto can = section(it.filePath(), "Desktop Entry").value("MimeType").split(';', Qt::SkipEmptyParts);
            if (std::any_of(types.begin(), types.end(), [&](const QString& type) { return can.contains(type); }))
                also << id;
        }
    also.sort();
    QVariantList all;
    QStringList  seen;
    for (const auto& id : order + also) {
        const auto app = section(fileOf(id), "Desktop Entry");
        if (seen.contains(id) || (never.contains(id) && id != standard) || app.isEmpty() || app.value("NoDisplay") == "true" || app.value("Hidden") == "true" || id == "org.dynos.Vault.desktop")
            continue;
        seen << id;
        all << QVariantMap{{"id", id}, {"name", app.value("Name", id)}, {"standard", id == standard || (standard.isEmpty() && all.isEmpty())}};
    }
    return all;
}

QString Apps::open(const QString& id, const QStringList& paths) {
    const auto file = fileOf(id);
    if (file.isEmpty())
        return "This app is not installed any more.";
    if (const auto why = Tools::missing({"gio"}); !why.isEmpty())
        return why;
    // gio reads the line in the desktop file as it is meant to be read, and starts terminals where they are wanted.
    return QProcess::startDetached("gio", QStringList{"launch", file} + paths) ? QString() : QStringLiteral("The app does not start.");
}
void Apps::setStandard(const QString& id, const QString& mime) { QProcess::startDetached("gio", {"mime", mime, id}); }
