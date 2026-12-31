// For the tests of all apps: a session that ends, and the desktop that opens the app again in the next one (../Held.hpp).
#pragma once
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>

class Again {
  public:
    explicit Again(const QString& folder) : m_folder(folder) {
        QDir().mkpath(folder + "/run");
        qputenv("XDG_STATE_HOME", (folder + "/state").toLocal8Bit());
        qputenv("XDG_RUNTIME_DIR", (folder + "/run").toLocal8Bit());
        QFile::setPermissions(folder + "/run", QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("HYPRLAND_INSTANCE_SIGNATURE", "commit_12_34");
    }
    ~Again() {
        for (const auto* name : {"XDG_STATE_HOME", "XDG_RUNTIME_DIR", "HYPRLAND_INSTANCE_SIGNATURE", "DYNOS_REOPEN"})
            qunsetenv(name);
    }
    QString file() const { return QStringLiteral("%1/state/dynos/reopen/12_34/%2-%3.json").arg(m_folder, QCoreApplication::applicationName()).arg(QCoreApplication::applicationPid()); }
    QJsonArray kept() const {
        QFile f(file());
        return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).array() : QJsonArray();
    }
    // What is written down now is what the next start gets.
    bool begins() const {
        QFile::remove(m_folder + "/before.json");
        return QFile::copy(file(), m_folder + "/before.json") && qputenv("DYNOS_REOPEN", (m_folder + "/before.json").toLocal8Bit());
    }
    void ends(bool yes) const {
        QFile f(m_folder + "/run/dynos-leaving");
        if (f.open(QIODevice::WriteOnly) && yes)
            f.write("12_34");
    }

  private:
    QString m_folder;
};
