// The ground that tests stand on: a home of their own, pretended programs in front of all others, pretended films.
#pragma once
#include "Places.hpp"
#include "Player.hpp"
#include "Pretend.hpp"
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QTemporaryDir>

class Ground {
  public:
    Ground() {
        Places::root = home.path();
        qputenv("HOME", home.path().toUtf8());
        for (const auto& [name, folder] : {std::pair{"XDG_CONFIG_HOME", ".config"}, {"XDG_CACHE_HOME", ".cache"}, {"XDG_STATE_HOME", ".local/state"}, {"XDG_DATA_HOME", ".local/share"}, {"XDG_RUNTIME_DIR", "run"}})
            QDir().mkpath(home.filePath(folder)), qputenv(name, home.filePath(folder).toUtf8());
        QFile::setPermissions(home.filePath("run"), QFile::ReadOwner | QFile::WriteOwner | QFile::ExeOwner);
        qputenv("DBUS_SESSION_BUS_ADDRESS", "unix:path=/nowhere"); // no test speaks to the desktop of the person who runs it
        qputenv("PHOTON_LOG", home.filePath("log").toUtf8());
        QDir().mkpath(home.filePath("bin"));
        for (const auto* name : {"ffmpeg", "ffprobe", "wf-recorder", "gpu-screen-recorder", "slurp", "pactl", "hyprctl"})
            QFile::link(PHOTON_TOOLS, home.filePath("bin/") + name);
        qputenv("PATH", home.filePath("bin").toUtf8() + ':' + qgetenv("PATH"));
        // A recorder for windows, and one camera.
        write("window.sh", "exec \"$HOME/bin/wf-recorder\" -f \"$2\"\n");
        qputenv("PHOTON_WINDOW_RECORDER", home.filePath("window.sh").toUtf8());
        QDir().mkpath(home.filePath("cameras/video0"));
        write("cameras/video0/index", "0\n"), write("cameras/video0/name", "FaceTime HD Camera\n");
        qputenv("PHOTON_CAMERAS", home.filePath("cameras").toUtf8());
        Engine::maker = [](QObject* parent) { return new Pretend(parent); };
    }
    QString write(const QString& name, const QByteArray& what) const {
        const auto path = home.filePath(name);
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        if (f.open(QIODevice::WriteOnly))
            f.write(what);
        return path;
    }
    QString film(const QString& name, const QByteArray& facts = "{\"length\": 120}") const { return write(name, facts); }
    QString log() const {
        QFile f(home.filePath("log"));
        return f.open(QIODevice::ReadOnly) ? QString::fromUtf8(f.readAll()) : QString();
    }
    void clearLog() const { QFile::remove(home.filePath("log")); }
    QTemporaryDir home;
};
