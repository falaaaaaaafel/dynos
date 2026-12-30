// How others reach Vault over D-Bus: "Show in folder" of any app, and a second start, which opens a window in the first.
#pragma once
#include <QObject>
#include <QStringList>

class Vault;

class FileManager1 : public QObject {                          // org.freedesktop.FileManager1, as in the specification
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.freedesktop.FileManager1")
  public:
    explicit FileManager1(Vault& vault);

  public slots:
    void ShowFolders(const QStringList& uris, const QString& startup);
    void ShowItems(const QStringList& uris, const QString& startup);
    void ShowItemProperties(const QStringList& uris, const QString& startup);

  private:
    Vault& m_vault;
};

class Instance : public QObject {                              // org.dynos.Vault
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dynos.Vault")
  public:
    explicit Instance(Vault& vault);

  public slots:
    void Open(const QStringList& locations);                   // none: a window as the settings want it
    void Look(const QStringList& uris);                        // what is in the first of them, without opening it
    // A job for the desktop, which has no windows. "take": what was dropped, copied or moved as is usual.
    void Do(const QString& verb, const QStringList& what, const QString& into, const QStringList& names);

  private:
    Vault& m_vault;
};

namespace Bus {
    // True if another Vault runs already and has taken over what this one should open. `quiet`: that is nothing.
    bool        handedOver(const QStringList& locations, bool quiet = false);
    void        serve(Vault& vault);
    QStringList absolute(const QStringList& given);            // "." means nothing to the other one
}
