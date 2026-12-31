import QtQuick
import Quickshell
import Quickshell.Wayland
import "../kit"
import "Reach.js" as Reach

// The one place where menus of the desktop open: the Dock's, the desktop's. Those of apps are in the island (desktop/MenuServer.qml).
// A click beside one closes it, and nothing below gets that click.
Scope {
    id: menus
    required property var look
    property var screen
    property string owner: ""             // who opened it
    property var place: null              // { x, y, up }: where it hangs, on the screen
    property var items: []
    readonly property bool open: owner !== ""
    readonly property var whole: screen ? { width: screen.width, height: screen.height } : { width: 1440, height: 900 }
    property var area: ({ x: 0, y: 0, width: 1, height: 1 }) // of the screen, for the menu and all that open from it
    signal gone(string owner)

    // All of it is laid out before there is a panel, so the panel has its size and its place from the first picture on.
    function show(who, what, at) {
        place = at
        items = what
        sheet.layOut()
        area = Reach.panel(Reach.menu(what, sheet.x, sheet.y, sheet.width, sheet.height, whole, text => letters.advanceWidth(text)), whole)
        owner = who
        sheet.open = false
        sheet.open = true
    }
    function close() { if (!open) return; const was = owner; owner = ""; sheet.open = false; gone(was) }
    FontMetrics { id: letters; font { family: menus.look.font; pixelSize: 13 } }

    Beside {
        screen: menus.screen
        visible: menus.open
        hole: Qt.rect(menus.area.x, menus.area.y, menus.area.width, menus.area.height)
        WlrLayershell.namespace: "dynos-menu-beside"
        onClicked: menus.close()
    }
    PanelWindow {
        id: panel
        screen: menus.screen
        anchors { top: true; left: true }
        margins { left: menus.area.x; top: menus.area.y }
        implicitWidth: menus.area.width
        implicitHeight: menus.area.height
        visible: menus.open
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "dynos-menu"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: menus.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        mask: Region { width: menus.open ? panel.width : 0; height: menus.open ? panel.height : 0 }
        BackgroundEffect.blurRegion: GlassArea { pane: sheet.pane }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: menus.close() }
        Item {                            // the whole screen, of which the panel shows a part
            x: -menus.area.x
            y: -menus.area.y
            width: menus.whole.width
            height: menus.whole.height
            MenuSheet {
                id: sheet
                look: menus.look
                items: menus.items
                most: menus.whole.height - 60
                width: implicitWidth
                height: implicitHeight
                upwards: menus.place ? menus.place.up === true : false
                fades: false
                fromX: menus.place ? (menus.place.x - x) / Math.max(1, width) : 0
                x: menus.place ? Math.round(Math.max(6, Math.min(menus.whole.width - width - 6, menus.place.x - (menus.place.centred ? width / 2 : 0)))) : 0
                y: menus.place ? Math.round(Math.max(6, Math.min(menus.whole.height - height - 6, menus.place.y - (upwards ? height : 0)))) : 0
                onChosen: item => { menus.close(); if (item.run) item.run() }
                onClosed: menus.close()
            }
        }
    }
}
