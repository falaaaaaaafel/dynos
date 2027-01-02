// A menu as a window of its own. It hangs from the window of the app and may reach over the edges of it: the compositor finds the
// room for it on the screen, lays the glass behind it and moves it (packages/hyprland/dynos/Morphing.cpp). QML has it in kit/MenuPop.qml.
#pragma once
#include <QRect>

class QWindow;

namespace Hang {
    // Whether that works here: on Wayland, and with glass behind menus (decoration:blur:popups), or where no glass is wanted.
    bool can(bool solid);
    // To be called before it is shown. `at` is what it hangs from, in the window `from`: a menu opens at the right of it and downwards, or
    // at the left, or upwards. Where there is no room it turns to the other side or moves up. `around`: that much of each side is shadow.
    // `beside`: a submenu, whose place is the whole row and not a point.
    void hang(QWindow* menu, QWindow* from, const QRect& at, bool left, bool up, bool beside, int around);
}
