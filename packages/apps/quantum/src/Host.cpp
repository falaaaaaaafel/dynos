#include "Host.hpp"
#include "Glyphs.hpp"

#include <QDBusConnection>
#include <QDBusConnectionInterface>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDir>
#include <QFile>
#include <QFontDatabase>
#include <QGuiApplication>
#include <QLocalSocket>
#include <QQmlEngine>
#include <QRegularExpression>
#include <QUrl>
#include <unistd.h>

// -e takes everything after it, as xterm has always done. What is not known here is for Dynos::run.
Asked Asked::from(int argc, char** argv) {
    Asked a;
    a.rest << QString::fromLocal8Bit(argv[0]);
    for (int i = 1; i < argc; ++i) {
        const QString word = QString::fromLocal8Bit(argv[i]), name = word.section('=', 0, 0);
        const auto    value = [&] {
            if (word.contains('='))
                return word.section('=', 1);
            if (i + 1 < argc)
                return QString::fromLocal8Bit(argv[++i]);
            a.wrong = name + " needs a value.";
            return QString();
        };
        if (word == "-e" || word == "--") {
            while (++i < argc)
                a.command << QString::fromLocal8Bit(argv[i]);
            if (a.command.isEmpty())
                a.wrong = word + " needs a command.";
        } else if (name == "--working-directory" || word == "-d")
            a.folder = QDir::current().absoluteFilePath(value());
        else if (name == "--title" || word == "-T")
            a.title = value();
        else if (name == "--class")
            value();                      // the desktop knows us by one name only
        else if (word == "--drop")
            a.drop = true;
        else if (word == "--help" || word == "-h")
            a.help = true;
        else {
            a.rest << word;
            if (word == "--qml" && i + 1 < argc)
                a.rest << QString::fromLocal8Bit(argv[++i]);
        }
    }
    return a;
}

QStringList sshNames(const QString& path, int depth) {
    QStringList out;
    QFile       file(path);
    if (depth > 4 || !file.open(QIODevice::ReadOnly))
        return out;
    for (const QString& raw : QString::fromUtf8(file.read(1 << 20)).split('\n')) {
        static const QRegularExpression parts("^\\s*(\\w+)\\s*[=\\s]\\s*(.*)$"); // “Host a b” or “Host = a b”
        const auto        line  = parts.match(raw);
        const QString     key   = line.captured(1).toLower();
        const QStringList words = line.captured(2).simplified().split(' ', Qt::SkipEmptyParts);
        for (const QString& word : words) {
            if (key == "host" && !word.contains(QRegularExpression("[*?!\"]")) && !word.startsWith('-') && !out.contains(word))
                out << word;
            else if (key == "include") {
                const QFileInfo wanted(word.startsWith("~/") ? QDir::homePath() + word.mid(1) : QDir(QFileInfo(path).path()).absoluteFilePath(word));
                for (const QFileInfo& found : wanted.dir().entryInfoList({wanted.fileName()}, QDir::Files))
                    out += sshNames(found.filePath(), depth + 1);
            }
        }
    }
    out.removeDuplicates();
    return out;
}

static QString address() {
    const QString folder = qEnvironmentVariable("XDG_RUNTIME_DIR", QDir::tempPath());
    return folder + "/dynos-quantum-" + QString::number(getuid());
}

Host::Host(Asked asked, QString scripts, QObject* parent) : QObject(parent), m_asked(std::move(asked)), m_scripts(std::move(scripts)) {
    QDBusConnection::sessionBus().connect("org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "ActionInvoked", this, SLOT(activated(uint, QString)));
    connect(&m_server, &QLocalServer::newConnection, this, [this] {
        while (QLocalSocket* s = m_server.nextPendingConnection()) {
            connect(s, &QLocalSocket::readyRead, this, [this, s] { emit called(QString::fromUtf8(s->read(64)).trimmed()); });
            connect(s, &QLocalSocket::disconnected, s, &QObject::deleteLater);
        }
    });
}

QVariantMap Host::asked() const { return {{"command", m_asked.command}, {"folder", m_asked.folder}, {"title", m_asked.title}, {"drop", m_asked.drop}}; }

QStringList Host::fonts() const {
    QStringList out;
    for (const QString& name : QFontDatabase::families())
        if (QFontDatabase::isFixedPitch(name) && !name.startsWith('.') && !name.contains("Emoji") && !QFontDatabase::isPrivateFamily(name))
            out << name;
    return out;
}

QString Host::font() const { return Glyphs::family({}); }

// Qt asks the same before it hands menus over.
bool Host::menus() const {
    const QString platform = QGuiApplication::platformName();
    if (platform == "cocoa")
        return true;
    if (!platform.startsWith("wayland") && platform != "xcb")
        return false;
#ifdef Q_OS_MACOS
    return false;
#else
    const auto* bus = QDBusConnection::sessionBus().interface();
    return bus && bus->isServiceRegistered("com.canonical.AppMenu.Registrar");
#endif
}

QString Host::keys(const QString& signs) const {
#ifdef Q_OS_MACOS                       // here Qt swaps the two: see Keys.hpp
    static constexpr const char *COMMAND = "Ctrl+", *CONTROL = "Meta+";
#else
    static constexpr const char *COMMAND = "Meta+", *CONTROL = "Ctrl+";
#endif
    static const QHash<QChar, QString> names{{u'⌘', COMMAND}, {u'⌃', CONTROL}, {u'⌥', "Alt+"}, {u'⇧', "Shift+"}, {u'←', "Left"}, {u'→', "Right"}, {u'↑', "Up"}, {u'↓', "Down"}, {u'↩', "Return"}, {u'⇥', "Tab"}, {u'−', "-"}};
    QString out;
    for (const QChar c : signs)
        out += names.value(c, c);
    return out;
}

Session* Host::open(const QStringList& command, const QString& folder, bool greets) {
    auto* s = new Session(command, folder, m_scripts);
    s->setGreets(greets);
    QQmlEngine::setObjectOwnership(s, QQmlEngine::CppOwnership);
    return s;
}

QStringList Host::servers() const { return sshNames(QDir::homePath() + "/.ssh/config"); }

QString Host::shortened(const QString& folder) const {
    const QString home = QDir::homePath();
    return folder == home ? "~" : folder.startsWith(home + '/') ? '~' + folder.mid(home.size()) : folder;
}

QString Host::quoted(const QVariantList& files) const {
    QString out;
    for (const QVariant& f : files) {
        const QUrl url  = f.toUrl();
        QString    path = url.isLocalFile() ? url.toLocalFile() : f.toString();
        out += '\'' + path.replace('\'', "'\\''") + "' ";
    }
    return out;
}

void Host::notify(const QString& title, const QString& body, const QString& id) {
    auto m = QDBusMessage::createMethodCall("org.freedesktop.Notifications", "/org/freedesktop/Notifications", "org.freedesktop.Notifications", "Notify");
    m << "Quantum" << 0u << "org.dynos.Quantum" << title << body.toHtmlEscaped() << QStringList{"default", "Show"} << QVariantMap{{"desktop-entry", "org.dynos.Quantum"}} << -1;
    auto* waits = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(m), this);
    connect(waits, &QDBusPendingCallWatcher::finished, this, [this, waits, id] {
        if (const QDBusPendingReply<uint> number = *waits; number.isValid())
            m_notes[number.value()] = id;
        waits->deleteLater();
    });
}

void Host::activated(uint notification, const QString&) {
    if (m_notes.contains(notification))
        emit noticed(m_notes.take(notification));
}

bool Host::call(const QString& what) {
    QLocalSocket other;
    other.connectToServer(address());
    if (!other.waitForConnected(300))
        return false;
    other.write(what.toUtf8() + '\n');
    other.waitForBytesWritten(300);
    return true;
}

bool Host::listen() {
    QLocalServer::removeServer(address()); // nobody answered there
    m_server.setSocketOptions(QLocalServer::UserAccessOption);
    return m_server.listen(address());
}
