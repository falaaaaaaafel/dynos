// Asks the user for files with the dialog of the desktop (xdg-desktop-portal). Where there is none, QML shows one: see
// Choose.qml.
#pragma once
#include <QJSValue>
#include <QObject>
#include <QStringList>
#include <QVariant>

class Chooser : public QObject {
    Q_OBJECT
  public:
    explicit Chooser(QObject* parent = nullptr);
    // `kinds`: film, sound, words, all, list, picture. `then` gets the paths; it is not called if the user changes their mind.
    Q_INVOKABLE void open(const QString& title, const QString& kind, bool many, const QJSValue& then);
    Q_INVOKABLE void folder(const QString& title, const QString& start, const QJSValue& then);
    Q_INVOKABLE void save(const QString& title, const QString& path, const QJSValue& then); // the whole path that is proposed
    Q_INVOKABLE void answer(const QStringList& uris);          // from the dialog in QML; none: given up

  signals:
    void wanted(const QVariantMap& what);                      // {title, mode: open|many|folder|save, filters, path}

  private slots:
    void portalSaid(uint code, const QVariantMap& results);

  private:
    void     ask(const QString& method, const QString& title, QVariantMap options, const QVariantMap& otherwise);
    QJSValue m_then;
    QString  m_request;
    bool     m_portal;
};
