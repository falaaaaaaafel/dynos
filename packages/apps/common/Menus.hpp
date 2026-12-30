// The menus of our apps, for the desktop: it shows them in its island. Who wants them asks on the session bus, at
//   org.dynos.Menus.p<process>  /org/dynos/Menus  org.dynos.Menus
//     All() -> s            the menus of the window that has the keyboard, or had it last, as JSON: [{ title or label, items }]
//     Choose(s id, s value) one of them; the value as JSON in a list, "[]" for none
// Nothing is kept or sent in advance, so nothing can be out of date.
#pragma once
#include <QJSValue>
#include <QObject>
#include <QPointer>
#include <QVariant>
#include <QWindow>

class Menus : public QObject {
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "org.dynos.Menus")

  public:
    explicit Menus(QObject* parent = nullptr);
    // all() gives the menus as JSON, choose(id, value) does what one of them says.
    void           add(QWindow* window, const QJSValue& all, const QJSValue& choose);
    static QString name(qint64 process) { return QString("org.dynos.Menus.p%1").arg(process); }

  public slots:
    QString All();
    void    Choose(const QString& id, const QString& value);

  private:
    struct Offer {
        QPointer<QWindow> window;
        QJSValue          all, choose;
    };
    Offer*            front();
    void              run(QPointer<QWindow> window, const QString& id, const QVariant& value);
    QList<Offer>      m_offers;
    QPointer<QWindow> m_last;
};
