// What every app of dynOS needs from the desktop: its colours and its physics, and what a window can ask of it.
// QML sees it as `desk`. The desktop writes ~/.local/state/dynos/look.json; a change is there at once.
#pragma once
#include <QColor>
#include <QFileSystemWatcher>
#include <QObject>
#include <QRectF>
#include <QUrl>
#include <QVariant>
#include <functional>

class Held;
class Menus;
class QJSValue;
class QQmlApplicationEngine;

class Desk : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool dark MEMBER m_dark NOTIFY changed)
    Q_PROPERTY(bool solid MEMBER m_solid NOTIFY changed)       // no glass: high contrast, or a computer that cannot
    Q_PROPERTY(double bend MEMBER m_bend NOTIFY changed)       // how much the edge of the glass bends what is behind it
    Q_PROPERTY(double blur MEMBER m_blur NOTIFY changed)       // and how soft it makes that; 0: not at all
    Q_PROPERTY(double bare MEMBER m_bare NOTIFY changed)       // and how much less colour of its own it has than text needs
    Q_PROPERTY(QColor accent MEMBER m_accent NOTIFY changed)
    Q_PROPERTY(double gravity MEMBER m_gravity NOTIFY changed) // the same four as in Newton.js
    Q_PROPERTY(double friction MEMBER m_friction NOTIFY changed)
    Q_PROPERTY(double amount MEMBER m_amount NOTIFY changed)
    Q_PROPERTY(double tempo MEMBER m_tempo NOTIFY changed)
    Q_PROPERTY(QVariantList before READ before CONSTANT)       // what each window held when the session ended, if this app is opened again

  public:
    explicit Desk(QString file = {}, QObject* parent = nullptr);
    Q_INVOKABLE void    minimize();                            // the active window falls into the Dock
    // Where a window lets nothing through: the compositor makes no glass behind it. Told with the picture that it is true of.
    Q_INVOKABLE void    covers(QObject* window, const QRectF& part);
    Q_INVOKABLE void    cut(QObject* page, double radius);     // round corners for an item of a window of glass: see Cut.hpp
    // A menu as a window of its own that reaches over the edges of `from`: see Hang.hpp. Before it is shown.
    Q_INVOKABLE bool    hangs() const;
    Q_INVOKABLE void    hang(QObject* menu, QObject* from, const QRectF& at, bool left, bool up, bool beside, int around);
    Q_INVOKABLE void    open(const QUrl& what);                // with the app that is set for it
    Q_INVOKABLE void    copy(const QString& text);
    Q_INVOKABLE QString pasted() const;
    // Hands the menus of a window to the desktop: all() gives them as JSON, choose(id, value) does one of them. See Menus.hpp.
    Q_INVOKABLE void    offer(QObject* window, const QJSValue& all, const QJSValue& choose);
    Menus*              menus() const { return m_menus; }
    // What is chosen in the window in front, for the Touch Bar: { count, name } as JSON (packages/touchbar).
    Q_INVOKABLE void    picked(const QString& what);
    // On the icon in the Dock: how far something is (0..1, below 0: nothing), and how many things wait.
    Q_INVOKABLE void    tell(double fraction, int count = 0);
    Q_INVOKABLE void    sound(const QString& name);            // complete, dialog-error, trash-empty: if sounds are wanted at all
    Q_INVOKABLE QVariant remembered(const QString& name, const QVariant& otherwise = {}) const; // settings of this app
    Q_INVOKABLE void    remember(const QString& name, const QVariant& value);

    Q_INVOKABLE void    keep(const QString& windows);         // the same list in JSON, whenever it is another one. See Held.hpp
    QVariantList        before() const;

  signals:
    void changed();

  private:
    void               read();
    QString            m_file;
    Menus*             m_menus = nullptr;
    Held*              m_held;
    QFileSystemWatcher m_watch;
    bool               m_dark = false, m_solid = false;
    QColor             m_accent{"#0a84ff"};
    double             m_bend = 1, m_blur = 0.25, m_bare = 0;
    double             m_gravity = 9.80665, m_friction = 0.35, m_amount = 1, m_tempo = 1.6;
};

namespace Dynos {
    // Starts an app: `name` is "Sigma", its window is NAME/Main.qml. `prepare` may add things of its own to the engine.
    // `--qml FOLDER` takes the QML from somewhere else than /usr/share/dynos/apps, to try things out.
    // `--check` ends after two seconds, with an error if QML had something to say: for tests.
    int run(int argc, char** argv, const QString& name, const std::function<void(QQmlApplicationEngine&, Desk&)>& prepare = {});
}
