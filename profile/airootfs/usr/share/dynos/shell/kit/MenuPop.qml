import QtQuick
import QtQuick.Window
import "../look"

// A menu of an app, or a submenu of it, as a window of its own (packages/apps/common/Hang.hpp). It may reach over the edges of the app.
// The compositor finds its place, lays the glass behind it and lets it come out of the pointer. MenuLayer.qml makes them.
Window {
    id: pop
    property MenuSheet held: null
    property var host                    // who made it
    property bool up: false
    readonly property int around: 34      // of each side is shadow
    readonly property alias ground: ground
    signal dismissed()                    // the compositor took it away: a click somewhere else on the screen

    function hold(sheet) { held = sheet; sheet.spot = Qt.binding(() => Qt.point(pop.x, pop.y)) }
    // at: what it hangs from, in the window or in the menu `above`
    function hang(at, left, above) {
        const from = above ? above.Window.window : host.Window.window, room = above ? around : 0
        desk.hang(pop, from, Qt.rect(at.x + room, at.y + room, at.width, at.height), left, up, !!above, around)
        if (above) held.leftwards = Qt.binding(() => pop.x < above.Window.window.x)
        visible = true
    }
    width: (held ? held.width : 1) + 2 * around
    height: (held ? held.height : 1) + 2 * around
    color: "transparent"
    onVisibleChanged: if (!visible && held && held.open) dismissed()
    Connections { target: pop.held; function onOpenChanged() { if (!pop.held.open) { pop.visible = false; Qt.callLater(() => pop.destroy()) } } }

    Item {
        id: ground
        x: pop.around
        y: pop.around
        // Where nothing at all is drawn, the compositor makes no glass either.
        Rectangle { visible: pop.held !== null && !pop.held.look.solid; width: pop.width - 2 * pop.around; height: pop.height - 2 * pop.around; radius: pop.held ? pop.held.corner : 0; color: Qt.rgba(1, 1, 1, 0.01) }
    }
}
