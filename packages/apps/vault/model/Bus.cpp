#include "Bus.hpp"
#include "Vault.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QUrl>

namespace {
    constexpr auto NAME = "org.dynos.Vault", PATH = "/org/dynos/Vault";
    QString local(const QString& uri) { return uri.startsWith('/') ? QDir::cleanPath(uri) : QUrl(uri).isLocalFile() ? QDir::cleanPath(QUrl(uri).toLocalFile()) : QString(); }
}

FileManager1::FileManager1(Vault& vault) : QObject(&vault), m_vault(vault) {}
void FileManager1::ShowFolders(const QStringList& uris, const QString&) {
    for (const auto& uri : uris)
        if (const auto path = local(uri); !path.isEmpty())
            emit m_vault.wanted(path, {});
}
void FileManager1::ShowItems(const QStringList& uris, const QString&) {
    QMap<QString, QStringList> folders;                        // one window for each folder, with all of its files chosen
    for (const auto& uri : uris)
        if (const auto path = local(uri); !path.isEmpty())
            folders[QFileInfo(path).path()] << path;
    for (auto it = folders.begin(); it != folders.end(); ++it)
        emit m_vault.wanted(it.key(), it.value());
}
void FileManager1::ShowItemProperties(const QStringList& uris, const QString&) {
    QStringList paths;
    for (const auto& uri : uris)
        if (const auto path = local(uri); !path.isEmpty())
            paths << path;
    if (!paths.isEmpty())
        emit m_vault.infoWanted(paths);
}

Instance::Instance(Vault& vault) : QObject(&vault), m_vault(vault) {}
void Instance::Open(const QStringList& locations) {
    if (locations.isEmpty())
        emit m_vault.wanted({}, {});                           // the settings say where it begins
    for (const auto& location : locations)
        if (const QFileInfo info(location); !location.startsWith('/') || info.isDir())
            emit m_vault.wanted(location, {});
        else {                                                 // a file: its folder, with the file chosen, or what was in it
            emit m_vault.wanted(info.path(), {location});
            m_vault.unpack(location);
        }
}

void Instance::Look(const QStringList& uris) {
    if (const auto path = local(uris.value(0)); !path.isEmpty())
        emit m_vault.lookWanted(path);
}
void Instance::Do(const QString& verb, const QStringList& what, const QString& into, const QStringList& names) {
    // Nothing that cannot be taken back.
    static const QStringList known{"take", "copy", "move", "duplicate", "rename", "folder", "compress", "trash", "undo", "redo"};
    if (verb == "undo" || verb == "redo")
        return verb == "undo" ? m_vault.jobs()->undo() : m_vault.jobs()->redo();
    const auto               to = into.isEmpty() ? into : local(into);
    QStringList              paths;
    for (const auto& one : what)
        if (const auto path = local(one); !path.isEmpty())
            paths << path;
    const bool goes = verb == "rename" || verb == "trash";     // the others need a folder to put something in
    if (!known.contains(verb) || (verb != "folder" && paths.isEmpty()) || (!goes && !QFileInfo(to).isDir()))
        return qWarning("Vault: %s cannot be done", qPrintable(verb));
    if (verb == "take")
        m_vault.take(paths, to, {});
    else
        m_vault.jobs()->start(verb, paths, to, names, verb == "compress" ? QVariantMap{{"format", "zip"}} : QVariantMap{});
}

QStringList Bus::absolute(const QStringList& given) {
    static const QStringList own{"trash:", "recent:", "tag:", "search:"};
    QStringList              all;
    for (const auto& g : given) {
        const bool ours = std::any_of(own.begin(), own.end(), [&](const QString& o) { return g.startsWith(o); });
        all << (ours ? g : g.startsWith("file:") ? local(g) : QDir::cleanPath(QDir::current().absoluteFilePath(g)));
    }
    return all;
}
bool Bus::handedOver(const QStringList& locations, bool quiet) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || bus.registerService(NAME))
        return false;
    if (quiet)
        return true;
    auto open = QDBusMessage::createMethodCall(NAME, PATH, NAME, "Open");
    open << absolute(locations);
    return bus.call(open, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage; // it does not answer: then we do it
}
void Bus::serve(Vault& vault) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return;
    bus.registerObject(PATH, new Instance(vault), QDBusConnection::ExportAllSlots);
    bus.registerObject("/org/freedesktop/FileManager1", new FileManager1(vault), QDBusConnection::ExportAllSlots);
    // In the queue, if another file manager has the name: it is ours as soon as that one ends.
    bus.interface()->registerService("org.freedesktop.FileManager1", QDBusConnectionInterface::QueueService, QDBusConnectionInterface::AllowReplacement);
}
