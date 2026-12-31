// Servers and phones, by `gio mount`: gvfs shows them as folders below /run/user/UID/gvfs, and there they are like others.
#pragma once
#include <QObject>
#include <QProcess>
#include <QStringList>
#include <functional>

struct Remote {
    QString name, uri;                                         // "smb://nas/music", "mtp://Pixel_7"
    bool    mounted = false;
};

class Network : public QObject {
    Q_OBJECT
  public:
    explicit Network(QObject* parent = nullptr);
    ~Network() override;
    QList<Remote>        all() const { return m_all; }
    void                 open(const QString& uri, const QString& user = {}, const QString& password = {}); // mounts it if need be
    void                 leave(const QString& uri);
    static QList<Remote> read(const QString& listing);         // what `gio mount -l -i` says
    static bool          known(const QString& uri);            // a kind of address that gvfs can open

  signals:
    void changed();
    void opened(const QString& path);
    void failed(const QString& why);
    void wantsPassword(const QString& uri);

  private:
    using Then = std::function<void(int code, const QString& said)>;
    QProcess* run(const QStringList& arguments, const Then& then);
    void      refresh();
    void      show(const QString& uri);

    QList<Remote> m_all;
    QProcess      m_events;                                    // says a line whenever something comes or goes
};
