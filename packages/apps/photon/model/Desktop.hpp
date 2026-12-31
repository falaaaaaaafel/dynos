// What only the compositor can do for a window: its size, its shape, that it stays above the others; and which windows
// and screens there are. It asks Hyprland by its own program; elsewhere all of this does nothing.
#pragma once
#include "Tool.hpp"
#include <QJsonArray>
#include <QPointer>
#include <QRect>
#include <QVariant>
#include <functional>

class QQuickWindow;

class Desktop : public QObject {
    Q_OBJECT
    Q_PROPERTY(bool there READ there CONSTANT)
    Q_PROPERTY(QVariantList windows READ windows NOTIFY looked) // [{address, title, app, x, y, wide, high}], those one can see
    Q_PROPERTY(QVariantList screens READ screens NOTIFY looked) // [{name, title, x, y, wide, high, active}]
  public:
    explicit Desktop(QObject* parent = nullptr);
    bool         there() const { return m_there; }
    QVariantList windows() const { return m_windows; }
    QVariantList screens() const { return m_screens; }

    Q_INVOKABLE void resize(QQuickWindow* window, int wide, int high); // around its middle, and inside its screen
    Q_INVOKABLE void place(QQuickWindow* window, int x, int y);
    Q_INVOKABLE void pin(QQuickWindow* window, bool on);       // above all others, on every desktop
    Q_INVOKABLE void keepShape(QQuickWindow* window, bool on);
    Q_INVOKABLE void look();                                   // reads windows and screens again
    void             stopKey(bool on);                         // ⌃⌘Esc ends a recording, from everywhere
    static QVariantList windowsOf(const QByteArray& json, const QByteArray& screens, qint64 own);
    static QVariantList screensOf(const QByteArray& json);

  signals:
    void looked();

  private:
    void tell(QQuickWindow* window, std::function<QStringList(const QVariantMap& client)> what); // Lua, once the window is known there
    void next();                                               // the first wish, when its window is known
    void say(QStringList lua);
    void run(const QStringList& arguments, std::function<void(const QByteArray&)> then = {});
    struct Wish { QPointer<QQuickWindow> window; std::function<QStringList(const QVariantMap&)> what; int times = 0; };
    QList<Wish>  m_wishes;
    bool         m_there;
    QVariantList m_windows, m_screens;
};
