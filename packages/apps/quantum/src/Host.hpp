// What Quantum needs from the computer besides a shell. QML sees it as `host`.
#pragma once
#include "Session.hpp"
#include <QLocalServer>
#include <QVariant>

// What was asked for on the command line.
struct Asked {
    QStringList command, rest;            // rest: for Dynos::run
    QString     folder, title, wrong;
    bool        drop = false, help = false;
    static Asked from(int argc, char** argv);
};

QStringList sshNames(const QString& file, int depth = 0); // that can be used as they stand there: no patterns

class Host : public QObject {
    Q_OBJECT
    Q_PROPERTY(QVariantMap asked READ asked CONSTANT)     // { command, folder, title, drop }
    Q_PROPERTY(QStringList fonts READ fonts CONSTANT)     // in which all letters are equally wide
    Q_PROPERTY(QString font READ font CONSTANT)           // that is taken when none is chosen
    Q_PROPERTY(bool menus READ menus CONSTANT)            // the desktop shows the menus of a window: dynOS in its island

  public:
    Host(Asked asked, QString scripts, QObject* parent = nullptr);
    QVariantMap asked() const;
    QStringList fonts() const;
    QString     font() const;
    bool        menus() const;

    Q_INVOKABLE Session*    open(const QStringList& command, const QString& folder, bool greets = false); // whoever asks owns it
    Q_INVOKABLE QString     keys(const QString& signs) const;                        // “⇧⌘D” as Qt writes it
    Q_INVOKABLE QStringList servers() const;                                         // of ~/.ssh/config
    Q_INVOKABLE void        notify(const QString& title, const QString& body, const QString& id);
    Q_INVOKABLE QString     quoted(const QVariantList& files) const;                 // for the shell, with a space after each
    Q_INVOKABLE QString     shortened(const QString& folder) const;                  // ~ for the home

    static bool call(const QString& what);                // another Quantum with a drop window; false: there is none
    bool        listen();

  public slots:
    void activated(uint notification, const QString& action);

  signals:
    void called(const QString& what);                     // by a Quantum that was started later
    void noticed(const QString& id);                      // the user clicked a notification

  private:
    Asked                m_asked;
    QString              m_scripts;
    QLocalServer         m_server;
    QHash<uint, QString> m_notes;
};
