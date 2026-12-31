#include "Held.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QSaveFile>
#include <QStandardPaths>

Held::Held(QObject* parent) : QObject(parent) {
    if (const auto from = qEnvironmentVariable("DYNOS_REOPEN"); !from.isEmpty()) {
        qunsetenv("DYNOS_REOPEN");                             // it is for this app, not for what is started from it
        if (QFile f(from); f.open(QIODevice::ReadOnly))
            m_before = QJsonDocument::fromJson(f.readAll()).array().toVariantList();
    }
    // As in Reopen.qml: when the compositor began, and a number.
    m_session = qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE").section('_', 1);
    if (m_session.isEmpty() || m_session.contains('/'))
        return;
    m_file = QStringLiteral("%1/dynos/reopen/%2/%3-%4.json")
                 .arg(QStandardPaths::writableLocation(QStandardPaths::GenericStateLocation), m_session, QCoreApplication::applicationName())
                 .arg(QCoreApplication::applicationPid());
    m_soon.setSingleShot(true);
    m_soon.setInterval(1000);
    connect(&m_soon, &QTimer::timeout, this, &Held::write);
}

Held::~Held() {
    if (!m_file.isEmpty() && !ends())
        QFile::remove(m_file);
}

void Held::keep(const QString& json) {
    m_now = json.toUtf8();
    if (!m_file.isEmpty() && m_now != m_written)
        m_soon.start();
}

bool Held::ends() const {
    QFile f(QStandardPaths::writableLocation(QStandardPaths::RuntimeLocation) + "/dynos-leaving");
    return f.open(QIODevice::ReadOnly) && f.readAll().trimmed() == m_session.toUtf8();
}

void Held::write() {
    if (m_now == m_written)
        return;
    if (ends())                                                // or not: an app may want to save something first, and the session goes on
        return m_soon.start();
    // Names of files are nobody else's business.
    const auto folder = QFileInfo(m_file).path();
    if (!QFileInfo::exists(folder) && !(QDir().mkpath(folder) && QFile::setPermissions(folder, QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner)))
        return;
    QSaveFile f(m_file);
    if (f.open(QIODevice::WriteOnly) && f.write(m_now) == m_now.size() && f.commit())
        m_written = m_now;
}
