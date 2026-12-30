#include "Setup.hpp"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QTimer>
#include <algorithm>
#include <cmath>

Setup::Setup(QObject* parent, QString scripts, QStringList asRoot, QString power)
    : QObject(parent), m_scripts(std::move(scripts)), m_power(std::move(power)), m_asRoot(std::move(asRoot)) {
    connect(&m_eye, &QProcess::finished, this, [this](int code) {
        m_places = code == 0 ? QJsonDocument::fromJson(m_eye.readAllStandardOutput()).array().toVariantList() : QVariantList();
        const auto erases = [](const QVariant& p) { return !p.toMap().value("erase").toList().isEmpty(); };
        const auto size   = [](const QVariant& p) { return p.toMap().value("size").toDouble(); };
        std::stable_sort(m_places.begin(), m_places.end(), [&](const auto& a, const auto& b) { return erases(a) != erases(b) ? !erases(a) : size(a) > size(b); });
        m_looking = false;
        emit changed();
    });
    connect(&m_eye, &QProcess::errorOccurred, this, [this](auto error) { if (error == QProcess::FailedToStart) { m_looking = false; emit changed(); } });

    connect(&m_hand, &QProcess::readyReadStandardOutput, this, &Setup::read);
    const auto end = [this](bool good) {
        if (!m_working)
            return;
        read();
        m_working = false;
        emit changed();
        emit over(good, good ? QString() : m_why.isEmpty() ? QStringLiteral("The installation stopped before it was finished.") : m_why);
    };
    connect(&m_hand, &QProcess::finished, this, [end](int code, QProcess::ExitStatus how) { end(code == 0 && how == QProcess::NormalExit); });
    connect(&m_hand, &QProcess::errorOccurred, this, [end](auto error) { if (error == QProcess::FailedToStart) end(false); });

    auto* charger = new QTimer(this);
    connect(charger, &QTimer::timeout, this, &Setup::changed);
    charger->start(2000);
}
// The window cannot be closed while it installs, so all that can still run here is the reading of the disks.
Setup::~Setup() {
    disconnect(&m_eye, nullptr, this, nullptr);
    disconnect(&m_hand, nullptr, this, nullptr);
    m_eye.kill();
    m_eye.waitForFinished(1000);
}

void Setup::look() {
    if (m_looking)
        return;
    m_looking = true;
    emit changed();
    auto command = m_asRoot + QStringList{m_scripts + "/space.py", "list"};
    m_eye.start(command.takeFirst(), command);
}

QString Setup::accountFor(const QString& name) const {
    static const QRegularExpression other("[^a-z0-9]"), digits("^[0-9]+");
    return name.normalized(QString::NormalizationForm_KD).toLower().section(' ', 0, 0, QString::SectionSkipEmpty).remove(other).remove(digits).left(30);
}
// The same rules as in the script, which looks again.
bool Setup::nameFits(const QString& name) const {
    static const QRegularExpression bad("[:,\n]");
    return !name.trimmed().isEmpty() && !name.contains(bad);
}
bool Setup::accountFits(const QString& account) const {
    static const QRegularExpression good("^[a-z][a-z0-9_-]{0,30}\\z");
    return good.match(account).hasMatch() && account != "root" && account != "liveuser";
}

void Setup::begin(const QString& place, const QString& name, const QString& account, const QString& zone, const QString& password) {
    if (m_working)
        return;
    m_working = true;
    m_done    = 0;
    m_left    = -1;
    m_step    = "Getting ready";
    m_why.clear();
    m_clock.start();
    emit changed();
    auto command = m_asRoot + QStringList{m_scripts + "/install", place, name.trimmed(), account, zone};
    m_hand.start(command.takeFirst(), command);
    m_hand.write(password.toUtf8());                          // never on the command line, where others could read it
    m_hand.closeWriteChannel();
}
// "@@ 42 Copying dynOS" says how far it is, "@! …" what went wrong.
void Setup::read() {
    while (m_hand.canReadLine()) {
        const auto line = QString::fromUtf8(m_hand.readLine()).trimmed();
        if (line.startsWith("@! "))
            m_why = line.mid(3);
        if (!line.startsWith("@@ "))
            continue;
        m_done = std::clamp(line.section(' ', 1, 1).toDouble() / 100, m_done, 1.0);
        m_step = line.section(' ', 2);
        m_left = minutesLeft(m_done, m_clock.elapsed() / 1000.0);
        emit changed();
    }
}
int Setup::minutesLeft(double done, double seconds) {
    return done < 0.12 || seconds < 10 ? -1 : int(std::ceil(seconds / done * (1 - done) / 60));
}

bool Setup::plugged() const {
    bool battery = false;
    for (const auto& name : QDir(m_power).entryList(QDir::Dirs | QDir::NoDotAndDotDot)) {
        const auto of = [&](const char* what) { QFile f(m_power + '/' + name + '/' + what); return f.open(QIODevice::ReadOnly) ? f.readAll().trimmed() : QByteArray(); };
        if (of("type") == "Mains" || of("type") == "USB") {
            if (of("online") == "1")
                return true;
        } else if (of("type") == "Battery" && of("scope") != "Device")
            battery = true;
    }
    return !battery;
}
void Setup::restart() { QProcess::startDetached("systemctl", {"reboot"}); }
