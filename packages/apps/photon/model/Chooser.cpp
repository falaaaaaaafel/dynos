#include "Chooser.hpp"
#include "Media.hpp"

#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QRandomGenerator>
#include <QUrl>

struct Pattern { uint kind = 0; QString text; };
struct Sieve { QString name; QList<Pattern> patterns; };
Q_DECLARE_METATYPE(Pattern)
Q_DECLARE_METATYPE(Sieve)
QDBusArgument& operator<<(QDBusArgument& a, const Pattern& p) { a.beginStructure(); a << p.kind << p.text; a.endStructure(); return a; }
const QDBusArgument& operator>>(const QDBusArgument& a, Pattern& p) { a.beginStructure(); a >> p.kind >> p.text; a.endStructure(); return a; }
QDBusArgument& operator<<(QDBusArgument& a, const Sieve& s) { a.beginStructure(); a << s.name << s.patterns; a.endStructure(); return a; }
const QDBusArgument& operator>>(const QDBusArgument& a, Sieve& s) { a.beginStructure(); a >> s.name >> s.patterns; a.endStructure(); return a; }

namespace {
    constexpr auto PORTAL = "org.freedesktop.portal.Desktop", PATH = "/org/freedesktop/portal/desktop";
    QStringList endings(const QString& kind) { return kind == "picture" ? QStringList{"*.png", "*.jpg"} : kind == "list" ? QStringList{"*.m3u", "*.m3u8", "*.pls", "*.xspf"} : Media::filter(kind.toUtf8().constData()); }
    QString     called(const QString& kind) { return kind == "film" ? "Films" : kind == "sound" ? "Sounds" : kind == "words" ? "Subtitles" : kind == "list" ? "Playlists" : "Films and Sounds"; }
    QByteArray  bytes(const QString& path) { return QFile::encodeName(path) + '\0'; }
}

Chooser::Chooser(QObject* parent) : QObject(parent), m_portal(false) {
    qDBusRegisterMetaType<Pattern>(), qDBusRegisterMetaType<QList<Pattern>>(), qDBusRegisterMetaType<Sieve>(), qDBusRegisterMetaType<QList<Sieve>>();
    const auto bus = QDBusConnection::sessionBus();
    m_portal = bus.isConnected() && (bus.interface()->isServiceRegistered(PORTAL) || bus.interface()->activatableServiceNames().value().contains(PORTAL));
}

void Chooser::open(const QString& title, const QString& kind, bool many, const QJSValue& then) {
    m_then = then;
    Sieve sieve{called(kind), {}};
    for (const auto& e : endings(kind)) {                      // names are written both ways, and the dialog of GTK sees a difference
        QString any;
        for (const auto c : e)
            any += c.isLetter() ? QStringLiteral("[%1%2]").arg(c.toLower(), c.toUpper()) : QString(c);
        sieve.patterns << Pattern{0, any};
    }
    ask("OpenFile", title, {{"multiple", many}, {"filters", QVariant::fromValue(QList<Sieve>{sieve, {"All Files", {{0, "*"}}}})}}, {{"mode", many ? "many" : "open"}, {"filters", QStringList{called(kind) + " (" + endings(kind).join(' ') + ")", "All Files (*)"}}});
}
void Chooser::folder(const QString& title, const QString& start, const QJSValue& then) {
    m_then = then;
    ask("OpenFile", title, {{"directory", true}, {"current_folder", bytes(start)}}, {{"mode", "folder"}, {"path", start}});
}
void Chooser::save(const QString& title, const QString& path, const QJSValue& then) {
    m_then = then;
    ask("SaveFile", title, {{"current_name", QFileInfo(path).fileName()}, {"current_folder", bytes(QFileInfo(path).path())}}, {{"mode", "save"}, {"path", path}});
}

void Chooser::ask(const QString& method, const QString& title, QVariantMap options, const QVariantMap& otherwise) {
    auto here = otherwise;
    here["title"] = title;
    if (!m_portal)
        return emit wanted(here);
    auto       bus   = QDBusConnection::sessionBus();
    const auto token = QStringLiteral("photon%1").arg(QRandomGenerator::global()->generate());
    const auto path  = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(bus.baseService().mid(1).replace('.', '_'), token);
    if (!m_request.isEmpty())
        bus.disconnect(PORTAL, m_request, "org.freedesktop.portal.Request", "Response", this, SLOT(portalSaid(uint, QVariantMap)));
    m_request = path;                                          // listened to before it is asked, or the answer could be missed
    bus.connect(PORTAL, path, "org.freedesktop.portal.Request", "Response", this, SLOT(portalSaid(uint, QVariantMap)));
    options["handle_token"] = token;
    auto call = QDBusMessage::createMethodCall(PORTAL, PATH, "org.freedesktop.portal.FileChooser", method);
    call << QString() << title << options;
    auto* reply = new QDBusPendingCallWatcher(bus.asyncCall(call), this);
    connect(reply, &QDBusPendingCallWatcher::finished, this, [this, here](QDBusPendingCallWatcher* w) {
        if (w->isError())                                      // it is there, but it has no dialog
            m_portal = false, emit wanted(here);
        w->deleteLater();
    });
}
void Chooser::portalSaid(uint code, const QVariantMap& results) {
    QDBusConnection::sessionBus().disconnect(PORTAL, m_request, "org.freedesktop.portal.Request", "Response", this, SLOT(portalSaid(uint, QVariantMap)));
    m_request.clear();
    answer(code == 0 ? results["uris"].toStringList() : QStringList());
}
void Chooser::answer(const QStringList& uris) {
    QStringList paths;
    for (const auto& u : uris)
        if (const QUrl url(u); url.isLocalFile())
            paths << url.toLocalFile();
    auto then = std::exchange(m_then, QJSValue());
    if (paths.isEmpty() || !then.isCallable())
        return;
    auto* engine = qjsEngine(this);
    then.call({engine ? engine->toScriptValue(paths) : QJSValue(paths.first())});
}
