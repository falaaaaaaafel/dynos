// Asks for files with the dialog of the desktop, through xdg-desktop-portal.
#pragma once
#include <QJSValue>
#include <QObject>
#include <QUrl>
#include <QVariant>
#include <functional>

class Chooser : public QObject {
    Q_OBJECT
  public:
    explicit Chooser(QObject* parent = nullptr);
    // `kind`: "all", "pictures", "pdf". `then` gets a list of URLs, and is not called when nothing was chosen.
    Q_INVOKABLE void open(const QString& title, const QString& kind, bool many, const QJSValue& then);
    Q_INVOKABLE void folder(const QString& title, const QString& start, const QJSValue& then);
    Q_INVOKABLE void save(const QString& title, const QString& path, const QJSValue& then);
    std::function<QStringList(const QString& mode, const QString& path)> pretend; // the tests answer here, instead of a dialog

  signals:
    void missing();                                            // there is no dialog in this session

  private:
    void     ask(const QString& method, const QString& title, QVariantMap options, const QString& mode, const QString& path);
    void     answer(const QStringList& uris);
    QJSValue m_then;
};

// Other requests to the portal have the same form: a path that is listened to, a call, one answer.
namespace Portal {
    using Then = std::function<void(bool ok, const QVariantMap& results)>;
    void ask(const QString& interface, const QString& method, QVariantList arguments, QVariantMap options, Then then);
}
