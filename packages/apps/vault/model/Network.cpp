#include "Network.hpp"
#include "../core/Tools.hpp"

#include <QRegularExpression>
#include <QUrl>

Network::Network(QObject* parent) : QObject(parent) {
    if (!Tools::missing({"gio"}).isEmpty())
        return;
    connect(&m_events, &QProcess::readyReadStandardOutput, this, [this] { m_events.readAllStandardOutput(); refresh(); });
    m_events.start("gio", {"mount", "--monitor"});
    refresh();
}

Network::~Network() {                                          // `gio mount --monitor` never ends by itself
    auto all = findChildren<QProcess*>();
    for (auto* p : all << &m_events) {
        p->disconnect(this);
        if (p->state() == QProcess::NotRunning)
            continue;
        p->kill();
        p->waitForFinished(200);
    }
}

bool Network::known(const QString& uri) {
    static const QStringList schemes{"smb", "sftp", "ftp", "ftps", "dav", "davs", "nfs", "afp", "mtp", "gphoto2", "afc"};
    const QUrl url(uri);
    return schemes.contains(url.scheme()) && !url.host().isEmpty();
}

QList<Remote> Network::read(const QString& listing) {
    static const QRegularExpression mount("^\\s*Mount\\(\\d+\\): (.*) -> (\\S+)\\s*$"), volume("^\\s*Volume\\(\\d+\\): (.*)$"), root("^\\s*activation_root=(\\S+)\\s*$");
    QList<Remote> all;
    QString       name;
    const auto    put = [&](const Remote& r) {                 // mounted, a phone is in the list twice
        if (r.uri.startsWith("file:"))
            return;                                            // a disk: UDisks2 knows it better
        for (auto& other : all)
            if (QUrl(other.uri).host() == QUrl(r.uri).host() && QUrl(other.uri).scheme() == QUrl(r.uri).scheme() && (other.uri.startsWith(r.uri) || r.uri.startsWith(other.uri))) {
                other.mounted |= r.mounted;
                return;
            }
        all << r;
    };
    for (const auto& line : listing.split('\n')) {
        if (const auto m = mount.match(line); m.hasMatch())
            put({m.captured(1), m.captured(2), true});
        else if (const auto v = volume.match(line); v.hasMatch())
            name = v.captured(1);
        else if (const auto r = root.match(line); r.hasMatch())
            put({name, r.captured(1), false});
    }
    return all;
}

QProcess* Network::run(const QStringList& arguments, const Then& then) {
    auto* p      = new QProcess(this);
    auto  around = QProcessEnvironment::systemEnvironment();
    around.insert("LC_ALL", "C.UTF-8");
    p->setProcessEnvironment(around);
    p->setProcessChannelMode(QProcess::MergedChannels);
    connect(p, &QProcess::finished, this, [p, then](int code) { p->deleteLater(); then(code, p->property("said").toString() + QString::fromUtf8(p->readAll())); });
    connect(p, &QProcess::errorOccurred, this, [this, p](QProcess::ProcessError e) {
        if (e == QProcess::FailedToStart) {
            p->deleteLater();
            emit failed(Tools::missing({"gio"}));
        }
    });
    p->start("gio", arguments);
    return p;
}

void Network::refresh() {
    run({"mount", "-l", "-i"}, [this](int, const QString& said) {
        m_all = read(said);
        emit changed();
    });
}

void Network::show(const QString& uri) {                       // where is it as a folder?
    run({"info", uri}, [this](int, const QString& said) {
        static const QRegularExpression local("^local path: (.*)$", QRegularExpression::MultilineOption);
        if (const auto m = local.match(said); m.hasMatch())
            emit opened(m.captured(1));
        else
            emit failed("It is connected, but not to be seen as a folder. The package gvfs has to be complete.");
    });
}

void Network::open(const QString& uri, const QString& user, const QString& password) {
    for (const auto& r : m_all)
        if (r.uri == uri && r.mounted)
            return show(uri);
    // gio asks one thing after the other. Without a password it is told to go on as a guest.
    auto* p = run(password.isEmpty() && user.isEmpty() ? QStringList{"mount", "-a", uri} : QStringList{"mount", uri}, [this, uri, user](int code, const QString& said) {
        if (code == 0 || said.contains("already mounted"))
            return show(uri);
        if (user.isEmpty() && (said.contains("assword") || said.contains("ermission") || said.contains("uthenti") || said.contains("nonymous")))
            return emit wantsPassword(uri);
        emit failed(said.section(uri + ": ", -1).trimmed().section('\n', -1));
    });
    connect(p, &QProcess::readyRead, this, [p, user, password] {
        const auto now = QString::fromUtf8(p->readAll());
        p->setProperty("said", p->property("said").toString() + now);
        const auto question = now.trimmed().section('\n', -1);
        if (question.startsWith("User"))
            p->write(user.toUtf8() + '\n');
        else if (question.startsWith("Domain"))
            p->write("\n");
        else if (question.startsWith("Password"))
            p->write(password.toUtf8() + '\n');
    });
}
void Network::leave(const QString& uri) {
    run({"mount", "-u", uri}, [this](int code, const QString& said) { if (code) emit failed(said.trimmed()); });
}
