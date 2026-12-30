// Disks that come and go, by UDisks2 over D-Bus: a USB stick is mounted when it is chosen, and ejected before it is
// pulled out. Vault does not format anything.
#pragma once
#include <QDBusObjectPath>
#include <QObject>
#include <QVariantMap>
#include <functional>

using DriveObjects = QMap<QDBusObjectPath, QMap<QString, QVariantMap>>; // what GetManagedObjects answers
Q_DECLARE_METATYPE(DriveObjects)

struct Drive {
    QString id, name, mount, glyph;                            // id: its path on the bus; mount: empty if it is not mounted
    bool    ejects = false;
};

class Drives : public QObject {
    Q_OBJECT
  public:
    explicit Drives(QObject* parent = nullptr);
    QList<Drive>        all() const { return read(m_objects); }
    void                mount(const QString& id);
    void                eject(const QString& id);              // everything that is on the same device
    static QList<Drive> read(const DriveObjects& objects);

  signals:
    void changed();
    void mounted(const QString& path);
    void failed(const QString& why);

  private slots:
    void refresh();

  private:
    void         call(const QString& path, const char* interface, const char* method, const std::function<void(const QVariantList&)>& then);
    DriveObjects m_objects;
};
