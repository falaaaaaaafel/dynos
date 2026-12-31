#include "Bus.hpp"
#include "Media.hpp"
#include "Photon.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDir>
#include <QUrl>

namespace { constexpr auto NAME = "org.dynos.Photon", PATH = "/org/dynos/Photon"; }

Instance::Instance(Photon& photon) : QObject(&photon), m_photon(photon) {}
void Instance::Open(const QStringList& what) { emit m_photon.wanted(what); }
void Instance::Record(const QString& kind) {
    if (kind == "film" || kind == "sound" || kind == "screen")
        emit m_photon.recordWanted(kind);
}
void Instance::StopRecording() { m_photon.recorder()->finish(); }

Bus::Orders Bus::orders(const QStringList& given) {
    Orders o;
    for (int i = 0; i < given.size(); ++i) {
        if (given[i] == "--stop")
            o.stop = true;
        else if (given[i] == "--record")
            o.record = given.value(++i, "screen");
        else if (given[i].startsWith("file:"))
            o.open << QUrl(given[i]).toLocalFile();
        else                                                   // "." means nothing to the other one
            o.open << (Media::isAddress(given[i]) ? given[i] : QDir::cleanPath(QDir::current().absoluteFilePath(given[i])));
    }
    return o;
}
bool Bus::handedOver(const Orders& o) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected() || bus.registerService(NAME))
        return false;
    auto call = QDBusMessage::createMethodCall(NAME, PATH, NAME, o.stop ? "StopRecording" : o.record.isEmpty() ? "Open" : "Record");
    if (!o.stop)
        call << (o.record.isEmpty() ? QVariant(o.open) : QVariant(o.record));
    return bus.call(call, QDBus::Block, 3000).type() == QDBusMessage::ReplyMessage; // it does not answer: then we do it
}
void Bus::serve(Photon& photon) {
    if (auto bus = QDBusConnection::sessionBus(); bus.isConnected())
        bus.registerObject(PATH, new Instance(photon), QDBusConnection::ExportAllSlots);
}
