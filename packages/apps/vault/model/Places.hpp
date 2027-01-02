// What the sidebar shows: favourites, disks, servers and phones, saved searches and tags.
#pragma once
#include "Drives.hpp"
#include "Network.hpp"
#include <QVariantList>

class Places : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantList sections READ sections NOTIFY changed) // [{ id, title, rows: [{ id, name, glyph, location, tint, ejects }] }]

  public:
    explicit Places(QObject* parent = nullptr);
    QVariantList     sections() const;
    Q_INVOKABLE QVariantList usual() const;                    // the folders every home has, as rows
    Q_INVOKABLE void open(const QString& id);                  // a disk, a server or a phone: `opened` tells where it is
    Q_INVOKABLE void eject(const QString& id);
    Q_INVOKABLE void addFavourite(const QString& path, int at = -1);
    Q_INVOKABLE void dropFavourite(const QString& path);
    Q_INVOKABLE bool isFavourite(const QString& path) const { return favourites().contains(path); }
    Q_INVOKABLE void save(const QString& name, const QString& location); // a search
    Q_INVOKABLE void forget(const QString& location);
    Q_INVOKABLE bool isServer(const QString& uri) const { return Network::known(uri); }
    Q_INVOKABLE void connectTo(const QString& uri, const QString& user = {}, const QString& password = {}) { m_network.open(uri, user, password); }

  signals:
    void changed();
    void opened(const QString& path);
    void failed(const QString& why);
    void wantsPassword(const QString& uri);

  private:
    QStringList favourites() const;
    Drives      m_drives;
    Network     m_network;
};
