#include "Hang.hpp"

#include <QGuiApplication>
#include <QKeyEvent>
#include <QLocalSocket>
#include <QPointer>
#include <QWindow>
#ifndef Q_OS_MACOS
#include <QLibraryInfo>
#include <qpa/qplatformwindow_p.h>
#endif

// What the compositor says to one question: {"option": "...", "bool": true, "set": true}
static QByteArray asked(const QByteArray& what) {
    const QString place = qEnvironmentVariable("XDG_RUNTIME_DIR") + "/hypr/" + qEnvironmentVariable("HYPRLAND_INSTANCE_SIGNATURE") + "/.socket.sock";
    QLocalSocket  socket;
    socket.connectToServer(place);
    if (!socket.waitForConnected(100))
        return {};
    socket.write(what);
    socket.flush();
    QByteArray all;
    while (socket.waitForReadyRead(100))
        all += socket.readAll();
    return all;
}

// Qt gives the keys to the menu that opened last, where nothing listens: a window that is not the active one has no item with the focus.
// The window below it has kept that (MenuLayer.qml).
class Keys : public QObject {
  public:
    Keys(QWindow* menu, QWindow* from) : QObject(menu), m_from(from) { menu->installEventFilter(this); }

  protected:
    bool eventFilter(QObject*, QEvent* e) override {
        if (!m_from || (e->type() != QEvent::KeyPress && e->type() != QEvent::KeyRelease))
            return false;
        QCoreApplication::sendEvent(m_from, e);
        return true;
    }

  private:
    QPointer<QWindow> m_from;
};

bool Hang::can(bool solid) {
#ifdef Q_OS_MACOS
    return false;
#else
    // The margins are Qt's own business, as in Solid.cpp: with another Qt than the one it was built with, menus stay in the window.
    static const bool WAYLAND = QGuiApplication::platformName().startsWith("wayland") && QLibraryInfo::version().majorVersion() == QT_VERSION_MAJOR &&
        QLibraryInfo::version().minorVersion() == QT_VERSION_MINOR;
    if (!WAYLAND || solid)
        return WAYLAND;
    const auto said = asked("j/getoption decoration:blur:popups");
    return said.contains("true") || said.contains("\"int\": 1");
#endif
}

void Hang::hang(QWindow* menu, QWindow* from, const QRect& at, bool left, bool up, bool beside, int around) {
#ifndef Q_OS_MACOS
    enum { SLIDE_Y = 2, FLIP_X = 4, FLIP_Y = 8 };              // xdg_positioner.constraint_adjustment
    menu->setFlags(Qt::Popup | Qt::FramelessWindowHint);
    menu->setTransientParent(from);
    const auto side = left ? Qt::LeftEdge : Qt::RightEdge;
    menu->setProperty("_q_waylandPopupAnchorRect", at);
    menu->setProperty("_q_waylandPopupAnchor", uint((up ? Qt::TopEdge : beside || at.height() <= 1 ? Qt::TopEdge : Qt::BottomEdge) | (beside ? side : Qt::LeftEdge)));
    menu->setProperty("_q_waylandPopupGravity", uint((up ? Qt::TopEdge : Qt::BottomEdge) | side));
    menu->setProperty("_q_waylandPopupConstraintAdjustment", uint(FLIP_X | SLIDE_Y | (up && at.height() > 1 ? FLIP_Y : 0)));
    new Keys(menu, from);
    const QSize size = menu->size();
    menu->create();
    if (auto* wayland = menu->nativeInterface<QNativeInterface::Private::QWaylandWindow>())
        wayland->setCustomMargins(QMargins(around, around, around, around));
    menu->resize(size);
    menu->setMask(QRect(around, around, size.width() - 2 * around, size.height() - 2 * around)); // the shadow takes no clicks
#endif
}
