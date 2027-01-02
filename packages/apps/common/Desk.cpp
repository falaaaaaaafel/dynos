#include "Desk.hpp"
#include "Cut.hpp"
#include "Hang.hpp"
#include "Held.hpp"
#include "Menus.hpp"
#include "Solid.hpp"

#include <QClipboard>
#include <QCommandLineParser>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QGuiApplication>
#include <QIcon>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickWindow>
#include <QSettings>
#include <QStandardPaths>
#include <QTimer>

Desk::Desk(QString file, QObject* parent) : QObject(parent), m_file(std::move(file)), m_held(new Held(this)) {
    if (m_file.isEmpty())
        m_file = QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation) + "/dynos/look.json";
    // The folder too: a file that is replaced by a new one is no longer watched.
    connect(&m_watch, &QFileSystemWatcher::fileChanged, this, &Desk::read);
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, &Desk::read);
    m_watch.addPath(QFileInfo(m_file).path());
    read();
}

void Desk::read() {
    if (!m_watch.files().contains(m_file) && QFile::exists(m_file))
        m_watch.addPath(m_file);
    QFile f(m_file);
    if (!f.open(QIODevice::ReadOnly))
        return;
    const auto all = QJsonDocument::fromJson(f.readAll()).object(); // half a file reads as nothing, and keeps what is
    if (all.isEmpty())
        return;
    const auto physics = all["physics"].toObject();
    const auto within  = [&](const char* name, double low, double high, double old) {
        const auto v = physics[QLatin1String(name)];
        return v.isDouble() ? qBound(low, v.toDouble(), high) : old;
    };
    m_dark     = all["dark"].toBool(m_dark);
    m_solid    = all["solid"].toBool(m_solid);
    m_bend     = qBound(0.0, all["bend"].toDouble(m_bend), 1.0);
    m_blur     = qBound(0.0, all["blur"].toDouble(m_blur), 1.0);
    m_bare     = qBound(0.0, all["bare"].toDouble(m_bare), 1.0);
    m_gravity  = within("gravity", 0.5, 30, m_gravity);
    m_friction = within("friction", 0.02, 2, m_friction);
    m_amount   = within("amount", 0, 1, m_amount);
    m_tempo    = within("tempo", 1, 3, m_tempo);
    if (const QColor accent(all["accent"].toString()); accent.isValid())
        m_accent = accent;
    emit changed();
}

void Desk::minimize() {
    QProcess::startDetached("hyprctl", {"dynos", "minimize", "active"});
}

void Desk::covers(QObject* window, const QRectF& part) {
    if (auto* w = qobject_cast<QQuickWindow*>(window))
        Solid::of(w)->set(part);
}

void Desk::cut(QObject* page, double radius) {
    if (auto* item = qobject_cast<QQuickItem*>(page))
        Cut::of(item)->setRadius(radius);
}

bool Desk::hangs() const {
    return Hang::can(m_solid);
}

void Desk::hang(QObject* menu, QObject* from, const QRectF& at, bool left, bool up, bool beside, int around) {
    auto *w = qobject_cast<QWindow*>(menu), *below = qobject_cast<QWindow*>(from);
    if (w && below)
        Hang::hang(w, below, QRect(qRound(at.x()), qRound(at.y()), qMax(1, qRound(at.width())), qMax(1, qRound(at.height()))), left, up, beside, around);
}

void Desk::open(const QUrl& what) {
    QDesktopServices::openUrl(what);
}

void Desk::copy(const QString& text) {
    QGuiApplication::clipboard()->setText(text);
}

QString Desk::pasted() const {
    return QGuiApplication::clipboard()->text();
}

void Desk::offer(QObject* window, const QJSValue& all, const QJSValue& choose) {
    if (!m_menus)
        m_menus = new Menus(this);
    if (auto* w = qobject_cast<QWindow*>(window))
        m_menus->add(w, all, choose);
}

QVariant Desk::remembered(const QString& name, const QVariant& otherwise) const {
    return QSettings().value(name, otherwise);
}

void Desk::tell(double fraction, int count) {
    const QString file = QGuiApplication::desktopFileName();
    if (file.isEmpty())
        return;
    auto said = QDBusMessage::createSignal("/org/dynos/Dock", "com.canonical.Unity.LauncherEntry", "Update");
    said << QStringLiteral("application://%1.desktop").arg(file)
         << QVariantMap{{"progress", qBound(0., fraction, 1.)}, {"progress-visible", fraction >= 0}, {"count", qint64(count)}, {"count-visible", count > 0}};
    QDBusConnection::sessionBus().send(said);
}

void Desk::picked(const QString& what) {
    auto said = QDBusMessage::createSignal("/org/dynos/Menus", "org.dynos.Menus", "Chosen");
    said << what;
    QDBusConnection::sessionBus().send(said);
}

void Desk::sound(const QString& name) {
    QProcess::startDetached("qs", {"-p", "/usr/share/dynos/shell", "ipc", "call", "desktop", "sound", name});
}

void Desk::remember(const QString& name, const QVariant& value) {
    QSettings().setValue(name, value);
}

void Desk::keep(const QString& windows) {
    m_held->keep(windows);
}

QVariantList Desk::before() const {
    return m_held->before();
}

int Dynos::run(int argc, char** argv, const QString& name, const std::function<void(QQmlApplicationEngine&, Desk&)>& prepare) {
    // The desktop puts no title bar on org.dynos.*: these windows have their own.
    qputenv("QT_WAYLAND_DISABLE_WINDOWDECORATION", "1");
    QGuiApplication app(argc, argv);
    QGuiApplication::setOrganizationName("dynos");
    QGuiApplication::setApplicationName(name.toLower());
    QGuiApplication::setApplicationDisplayName(name);
    QGuiApplication::setDesktopFileName("org.dynos." + name);
    QGuiApplication::setWindowIcon(QIcon::fromTheme("org.dynos." + name));

    QCommandLineParser args;
    QCommandLineOption from("qml", "Take the QML from this folder.", "folder", "/usr/share/dynos/apps");
    QCommandLineOption check("check", "Start, look for mistakes, and end.");
    args.addOption(from);
    args.addOption(check);
    args.addPositionalArgument("what", "What to open.", "[what...]");
    args.addHelpOption();
    args.process(app);

    Desk                  desk;
    QQmlApplicationEngine engine;
    engine.rootContext()->setContextProperty("desk", &desk);
    engine.rootContext()->setContextProperty("given", args.positionalArguments());
    if (prepare)
        prepare(engine, desk);
    QObject::connect(&engine, &QQmlApplicationEngine::objectCreationFailed, &app, [] { QCoreApplication::exit(1); }, Qt::QueuedConnection);
    int warnings = 0;
    if (args.isSet(check)) {
        QObject::connect(&engine, &QQmlApplicationEngine::warnings, &app, [&](const auto& all) { warnings += all.size(); });
        QTimer::singleShot(2000, &app, [&] { QCoreApplication::exit(warnings > 0); });
    }
    engine.load(QUrl::fromLocalFile(QDir(args.value(from)).absoluteFilePath(name.toLower() + "/Main.qml")));
    return engine.rootObjects().isEmpty() ? 1 : app.exec();
}
