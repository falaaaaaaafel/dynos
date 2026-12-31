#include "Drives.hpp"
#include "Entry.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>

namespace {
    constexpr auto SERVICE = "org.freedesktop.UDisks2", ROOT = "/org/freedesktop/UDisks2";
    constexpr auto BLOCK = "org.freedesktop.UDisks2.Block", FILES = "org.freedesktop.UDisks2.Filesystem", DRIVE = "org.freedesktop.UDisks2.Drive";

    QString firstMount(const QVariantMap& files) {             // names of the kernel: bytes that end with a zero
        const auto v    = files["MountPoints"];
        const auto list = v.canConvert<QByteArrayList>() ? v.value<QByteArrayList>() : qdbus_cast<QByteArrayList>(v);
        return list.isEmpty() ? QString() : QString::fromUtf8(list.first().constData());
    }
    QString driveOf(const QVariantMap& block) { return block["Drive"].value<QDBusObjectPath>().path(); }
}

Drives::Drives(QObject* parent) : QObject(parent) {
    qDBusRegisterMetaType<QMap<QString, QVariantMap>>();
    qDBusRegisterMetaType<DriveObjects>();
    auto bus = QDBusConnection::systemBus();
    if (!bus.isConnected())
        return;
    for (const auto* what : {"InterfacesAdded", "InterfacesRemoved"})
        bus.connect(SERVICE, ROOT, "org.freedesktop.DBus.ObjectManager", what, this, SLOT(refresh()));
    bus.connect(SERVICE, QString(), "org.freedesktop.DBus.Properties", "PropertiesChanged", this, SLOT(refresh()));
    refresh();
}

QList<Drive> Drives::read(const DriveObjects& objects) {
    QList<Drive> all;
    for (auto it = objects.begin(); it != objects.end(); ++it) {
        const auto block = it.value()[BLOCK];
        if (!it.value().contains(FILES) || block["HintIgnore"].toBool() || block["IdUsage"].toString() != "filesystem")
            continue;
        const auto mount = firstMount(it.value()[FILES]);
        if (block["IdLabel"].toString().startsWith("DYNOS_")) // what dynOS was started from; the desktop leaves it out too
            continue;
        // The disks of the computer itself are its own business, unless someone has mounted one where the others are.
        if (block["HintSystem"].toBool() && !mount.startsWith("/run/media/") && !mount.startsWith("/media/") && !mount.startsWith("/mnt/"))
            continue;
        const auto drive = objects.value(QDBusObjectPath(driveOf(block)))[DRIVE];
        QString    name  = block["HintName"].toString();
        if (name.isEmpty())
            name = block["IdLabel"].toString();
        if (name.isEmpty())
            name = Say::size(block["Size"].toLongLong()) + " Disk";
        const auto bus = drive["ConnectionBus"].toString();
        all << Drive{it.key().path(), name, mount, bus == "usb" ? "usb" : bus == "sdio" ? "save" : "hard-drive", !mount.isEmpty() || drive["Ejectable"].toBool()};
    }
    return all;
}

void Drives::call(const QString& path, const char* interface, const char* method, const std::function<void(const QVariantList&)>& then) {
    auto message = QDBusMessage::createMethodCall(SERVICE, path, interface, method);
    if (qstrcmp(method, "GetManagedObjects") != 0)
        message << QVariantMap();
    message.setInteractiveAuthorizationAllowed(true);
    auto* wait = new QDBusPendingCallWatcher(QDBusConnection::systemBus().asyncCall(message, 60000), this);
    const bool asked = qstrcmp(method, "GetManagedObjects") != 0; // by the user: only then it matters that it failed
    connect(wait, &QDBusPendingCallWatcher::finished, this, [this, then, asked](QDBusPendingCallWatcher* w) {
        w->deleteLater();
        if (w->isError()) {
            if (asked)
                emit failed(w->error().message());
        } else
            then(w->reply().arguments());
    });
}

void Drives::refresh() {
    call(ROOT, "org.freedesktop.DBus.ObjectManager", "GetManagedObjects", [this](const QVariantList& answer) {
        m_objects = qdbus_cast<DriveObjects>(answer.value(0));
        emit changed();
    });
}
void Drives::mount(const QString& id) {
    call(id, FILES, "Mount", [this](const QVariantList& answer) { emit mounted(answer.value(0).toString()); });
}
void Drives::eject(const QString& id) {
    const auto  drive = driveOf(m_objects.value(QDBusObjectPath(id))[BLOCK]);
    QStringList left;
    for (auto it = m_objects.begin(); it != m_objects.end(); ++it)
        if (driveOf(it.value()[BLOCK]) == drive && it.value().contains(FILES) && !firstMount(it.value()[FILES]).isEmpty())
            left << it.key().path();
    // One after the other: only when the last one is unmounted may the device go.
    auto next = std::make_shared<std::function<void()>>();
    *next     = [this, drive, left, next]() mutable {
        if (!left.isEmpty())
            return call(left.takeFirst(), FILES, "Unmount", [next](const QVariantList&) { (*next)(); });
        const auto about = m_objects.value(QDBusObjectPath(drive))[DRIVE];
        if (about["Ejectable"].toBool())
            call(drive, DRIVE, "Eject", [](const QVariantList&) {});
        else if (about["CanPowerOff"].toBool())
            call(drive, DRIVE, "PowerOff", [](const QVariantList&) {});
    };
    (*next)();
}
