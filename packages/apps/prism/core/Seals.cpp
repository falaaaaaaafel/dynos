#include "Seals.hpp"
#include "Safe.hpp"

#include <QBuffer>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusInterface>
#include <QDBusMetaType>
#include <QDBusObjectPath>
#include <QDBusReply>
#include <QDir>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageAuthenticationCode>
#include <QRandomGenerator>
#include <QUuid>
#include <algorithm>

namespace {
    const QByteArray MARK = "PRISM1\n", PLAIN = "PRISM0\n";    // encrypted, and not
    QByteArray random(int n) {
        QByteArray b(n, 0);
        for (auto& c : b) c = char(QRandomGenerator::system()->bounded(256));
        return b;
    }
    QByteArray hmac(const QByteArray& what, const QByteArray& key) { return QMessageAuthenticationCode::hash(what, key, QCryptographicHash::Sha256); }
    QByteArray stream(QByteArray data, const QByteArray& start, const QByteArray& key) {
        for (qsizetype at = 0, n = 0; at < data.size(); at += 32, ++n) {
            QByteArray count(8, 0);
            for (int i = 0; i < 8; ++i) count[i] = char(quint64(n) >> (56 - 8 * i));
            const auto block = hmac(start + count, key);
            for (qsizetype i = 0; i < 32 && at + i < data.size(); ++i)
                data[at + i] = char(data[at + i] ^ block[i]);
        }
        return data;
    }
}

QByteArray Cipher::freshKey() { return random(32); }
QByteArray Cipher::closed(const QByteArray& plain, const QByteArray& key) {
    const auto start = random(16), body = stream(plain, start, hmac("hide", key));
    return start + body + hmac(start + body, hmac("prove", key));
}
std::optional<QByteArray> Cipher::opened(const QByteArray& b, const QByteArray& key) {
    if (b.size() < 48)
        return {};
    const auto was = b.right(32), is = hmac(b.chopped(32), hmac("prove", key));
    int        off = 0;
    for (int i = 0; i < 32; ++i)                               // all of it, always: the time tells nothing
        off |= was[i] ^ is[i];
    if (off)
        return {};
    return stream(b.mid(16, b.size() - 48), b.left(16), hmac("hide", key));
}

// ---- the keyring -------------------------------------------------------------------------------------------------------------------
struct Secret { QDBusObjectPath session; QByteArray parameters, value; QString type; };
Q_DECLARE_METATYPE(Secret)
static QDBusArgument& operator<<(QDBusArgument& a, const Secret& s) { a.beginStructure(); a << s.session << s.parameters << s.value << s.type; a.endStructure(); return a; }
static const QDBusArgument& operator>>(const QDBusArgument& a, Secret& s) { a.beginStructure(); a >> s.session >> s.parameters >> s.value >> s.type; a.endStructure(); return a; }
using Attributes = QMap<QString, QString>;
Q_DECLARE_METATYPE(Attributes)

std::optional<QByteArray> keyOfTheKeyring() {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return {};
    qDBusRegisterMetaType<Secret>();
    qDBusRegisterMetaType<Attributes>();
    const QString name = "org.freedesktop.secrets", root = "/org/freedesktop/secrets";
    QDBusInterface service(name, root, "org.freedesktop.Secret.Service", bus);
    service.setTimeout(5000);
    const auto opened = service.call("OpenSession", "plain", QVariant::fromValue(QDBusVariant(QString())));
    if (opened.type() != QDBusMessage::ReplyMessage || opened.arguments().size() < 2)
        return {};
    const auto session = opened.arguments()[1].value<QDBusObjectPath>();
    const Attributes ours{{"application", "org.dynos.Prism"}, {"purpose", "signatures"}};
    const auto found = service.call("SearchItems", QVariant::fromValue(ours));
    if (found.type() != QDBusMessage::ReplyMessage || found.arguments().size() < 2)
        return {};
    auto       open   = qdbus_cast<QList<QDBusObjectPath>>(found.arguments()[0]);
    const auto locked = qdbus_cast<QList<QDBusObjectPath>>(found.arguments()[1]);
    // A keyring that is locked asks for its password itself; the next time it may be open.
    const auto unlocked = [&](const QList<QDBusObjectPath>& what) {
        const auto r = service.call("Unlock", QVariant::fromValue(what));
        if (r.type() != QDBusMessage::ReplyMessage || r.arguments().size() < 2)
            return QList<QDBusObjectPath>();
        if (const auto prompt = r.arguments()[1].value<QDBusObjectPath>().path(); prompt.size() > 1)
            QDBusInterface(name, prompt, "org.freedesktop.Secret.Prompt", bus).asyncCall("Prompt", QString());
        return qdbus_cast<QList<QDBusObjectPath>>(r.arguments()[0]);
    };
    if (open.isEmpty() && !locked.isEmpty())
        open = unlocked(locked);
    if (!open.isEmpty()) {
        QDBusInterface   item(name, open[0].path(), "org.freedesktop.Secret.Item", bus);
        const QDBusReply<Secret> secret = item.call("GetSecret", QVariant::fromValue(session));
        return secret.isValid() && secret.value().value.size() == 32 ? std::optional(secret.value().value) : std::nullopt;
    }
    if (!locked.isEmpty())
        return {};
    const QString home = "/org/freedesktop/secrets/aliases/default";
    unlocked({QDBusObjectPath(home)});
    const QVariantMap about{{"org.freedesktop.Secret.Item.Label", "Prism signatures"}, {"org.freedesktop.Secret.Item.Attributes", QVariant::fromValue(ours)}};
    const Secret      fresh{session, {}, Cipher::freshKey(), "application/octet-stream"};
    QDBusInterface    collection(name, home, "org.freedesktop.Secret.Collection", bus);
    const auto        made = collection.call("CreateItem", about, QVariant::fromValue(fresh), true);
    if (made.type() != QDBusMessage::ReplyMessage || made.arguments().isEmpty() || made.arguments()[0].value<QDBusObjectPath>().path().size() < 2)
        return {};
    return fresh.value;
}

// ---- the file ----------------------------------------------------------------------------------------------------------------------
Seals::Seals(QString file, Key key) : m_file(std::move(file)), m_ask(std::move(key)) {}
const QList<Signature>& Seals::all() {
    load();
    return m_all;
}
Seals::State Seals::state() {
    load();
    return m_shut ? Shut : m_key ? Encrypted : Open;
}
void Seals::load() {
    if (std::exchange(m_loaded, true))
        return;
    m_key = m_ask ? m_ask() : std::nullopt;
    QByteArray b;
    try {
        b = Safe::read(m_file, 64 << 20);
    } catch (const Trouble&) {
        return;
    }
    QByteArray json;
    if (b.startsWith(MARK)) {
        const auto plain = m_key ? Cipher::opened(b.mid(MARK.size()), *m_key) : std::nullopt;
        m_shut = !plain;
        json   = plain.value_or(QByteArray());
    } else if (b.startsWith(PLAIN))
        json = b.mid(PLAIN.size());
    const auto list = QJsonDocument::fromJson(json).array();
    for (const auto& v : list) {
        const auto o = v.toObject();
        Signature  s;
        s.id   = o["id"].toString();
        s.name = o["name"].toString();
        s.wide = std::clamp(o["wide"].toDouble(3), 0.05, 50.);
        const auto p = o["points"].toArray();
        for (qsizetype i = 0; i + 1 < p.size(); i += 2)
            s.points << QPointF(p[i].toDouble(), p[i + 1].toDouble());
        if (const auto png = QByteArray::fromBase64(o["image"].toString().toLatin1()); !png.isEmpty())
            s.image = QImage::fromData(png, "PNG");
        if (!s.id.isEmpty() && (s.points.size() > 1 || !s.image.isNull()))
            m_all << s;
    }
    if (m_key && b.startsWith(PLAIN) && !m_all.isEmpty())      // there is a keyring now
        save();
}
void Seals::save() {
    QJsonArray all;
    for (const auto& s : m_all) {
        QJsonObject o{{"id", s.id}, {"name", s.name}, {"wide", s.wide}};
        QJsonArray  p;
        for (const auto& q : s.points) p << std::round(q.x() * 1e5) / 1e5 << std::round(q.y() * 1e5) / 1e5;
        o["points"] = p;
        if (!s.image.isNull()) {
            QByteArray b;
            QBuffer    f(&b);
            f.open(QIODevice::WriteOnly);
            s.image.save(&f, "PNG");
            o["image"] = QString::fromLatin1(b.toBase64());
        }
        all << o;
    }
    const auto json = QJsonDocument(all).toJson(QJsonDocument::Compact);
    QDir().mkpath(QFileInfo(m_file).path());
    Safe::write(m_file, m_key ? MARK + Cipher::closed(json, *m_key) : PLAIN + json);
    QFile::setPermissions(m_file, QFile::ReadOwner | QFile::WriteOwner);
}
void Seals::add(Signature s) {
    load();
    if (m_shut)
        throw Trouble("The keyring with the key for your signatures is locked.");
    if (s.id.isEmpty())
        s.id = QUuid::createUuid().toString(QUuid::WithoutBraces);
    m_all << s;
    save();
}
void Seals::remove(const QString& id) {
    load();
    if (m_shut)
        return;
    m_all.removeIf([&](const Signature& s) { return s.id == id; });
    save();
}
