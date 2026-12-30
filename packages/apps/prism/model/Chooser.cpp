#include "Chooser.hpp"
#include "core/Picture.hpp"

#include <QCoreApplication>
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusMetaType>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QFile>
#include <QFileInfo>
#include <QJSEngine>
#include <QPointer>
#include <QRandomGenerator>

struct GlobRule { uint kind = 0; QString text; };              // (sa(us)) is a filter for the portal
struct GlobList { QString name; QList<GlobRule> rules; };
Q_DECLARE_METATYPE(GlobRule)
Q_DECLARE_METATYPE(GlobList)
QDBusArgument&       operator<<(QDBusArgument& a, const GlobRule& r) { a.beginStructure(); a << r.kind << r.text; a.endStructure(); return a; }
const QDBusArgument& operator>>(const QDBusArgument& a, GlobRule& r) { a.beginStructure(); a >> r.kind >> r.text; a.endStructure(); return a; }
QDBusArgument&       operator<<(QDBusArgument& a, const GlobList& l) { a.beginStructure(); a << l.name << l.rules; a.endStructure(); return a; }
const QDBusArgument& operator>>(const QDBusArgument& a, GlobList& l) { a.beginStructure(); a >> l.name >> l.rules; a.endStructure(); return a; }

namespace {
    constexpr auto SERVICE = "org.freedesktop.portal.Desktop", PATH = "/org/freedesktop/portal/desktop", REQUEST = "org.freedesktop.portal.Request";
    GlobList globs(const QString& name, const QStringList& endings) {
        GlobList l{name, {}};
        for (const auto& e : endings) {
            QString any = "*.";                                // GTK sees a difference between .PDF and .pdf
            for (const auto c : e) any += c.isLetter() ? '[' + QString(c.toLower()) + c.toUpper() + ']' : QString(c);
            l.rules << GlobRule{0, any};
        }
        return l;
    }
}

class PortalAnswer : public QObject {                          // waits for one answer and is gone
    Q_OBJECT
  public:
    PortalAnswer(QString path, Portal::Then then) : QObject(qApp), m_path(std::move(path)), m_then(std::move(then)) {}
    void give(bool ok, const QVariantMap& results) {
        QDBusConnection::sessionBus().disconnect(SERVICE, m_path, REQUEST, "Response", this, SLOT(said(uint, QVariantMap)));
        deleteLater();
        if (auto then = std::exchange(m_then, nullptr)) then(ok, results);
    }
  public slots:
    void said(uint code, const QVariantMap& results) { give(code == 0, results); }

  private:
    QString      m_path;
    Portal::Then m_then;
};

void Portal::ask(const QString& interface, const QString& method, QVariantList arguments, QVariantMap options, Then then) {
    auto bus = QDBusConnection::sessionBus();
    if (!bus.isConnected())
        return then(false, {{"missing", true}});
    const auto token = QStringLiteral("prism%1").arg(QRandomGenerator::system()->generate());
    const auto path  = QStringLiteral("/org/freedesktop/portal/desktop/request/%1/%2").arg(bus.baseService().mid(1).replace('.', '_'), token);
    auto*      wait  = new PortalAnswer(path, std::move(then));
    bus.connect(SERVICE, path, REQUEST, "Response", wait, SLOT(said(uint, QVariantMap))); // before it is asked, or the answer could be missed
    options["handle_token"] = token;
    auto call = QDBusMessage::createMethodCall(SERVICE, PATH, "org.freedesktop.portal." + interface, method);
    arguments << options;
    call.setArguments(arguments);
    auto* sent = new QDBusPendingCallWatcher(bus.asyncCall(call), wait);
    QObject::connect(sent, &QDBusPendingCallWatcher::finished, wait, [wait](QDBusPendingCallWatcher* w) { if (w->isError()) wait->give(false, {{"missing", true}}); });
}

Chooser::Chooser(QObject* parent) : QObject(parent) { qDBusRegisterMetaType<GlobRule>(), qDBusRegisterMetaType<QList<GlobRule>>(), qDBusRegisterMetaType<GlobList>(), qDBusRegisterMetaType<QList<GlobList>>(); }
void Chooser::open(const QString& title, const QString& kind, bool many, const QJSValue& then) {
    m_then = then;
    const auto      pictures = Picture::endings();
    QList<GlobList> all;
    if (kind == "all") all << globs("Images and PDFs", pictures + QStringList{"pdf"});
    if (kind != "pdf") all << globs("Images", pictures);
    if (kind != "pictures") all << globs("PDFs", {"pdf"});
    all << GlobList{"All Files", {{0, "*"}}};
    ask("OpenFile", title, {{"multiple", many}, {"filters", QVariant::fromValue(all)}}, many ? "many" : "open", {});
}
void Chooser::folder(const QString& title, const QString& start, const QJSValue& then) {
    m_then = then;
    ask("OpenFile", title, {{"directory", true}, {"current_folder", QFile::encodeName(start) + '\0'}}, "folder", start);
}
void Chooser::save(const QString& title, const QString& path, const QJSValue& then) {
    m_then = then;
    ask("SaveFile", title, {{"current_name", QFileInfo(path).fileName()}, {"current_folder", QFile::encodeName(QFileInfo(path).path()) + '\0'}}, "save", path);
}
void Chooser::ask(const QString& method, const QString& title, QVariantMap options, const QString& mode, const QString& path) {
    if (pretend) {
        const auto all = pretend(mode, path);
        QMetaObject::invokeMethod(this, [this, all] { answer(all); }, Qt::QueuedConnection);
        return;
    }
    Portal::ask("FileChooser", method, {QString(), title}, options, [self = QPointer(this)](bool ok, const QVariantMap& r) {
        if (!self) return;
        if (r.contains("missing")) emit self->missing();
        self->answer(ok ? r["uris"].toStringList() : QStringList());
    });
}
void Chooser::answer(const QStringList& uris) {
    QVariantList all;
    for (const auto& u : uris)
        if (const auto url = u.startsWith('/') ? QUrl::fromLocalFile(u) : QUrl(u); url.isLocalFile()) all << QVariant(url);
    auto then = std::exchange(m_then, QJSValue());
    if (all.isEmpty() || !then.isCallable())
        return;
    if (auto* e = qjsEngine(this)) then.call({e->toScriptValue(all)});
}
#include "Chooser.moc"
