import QtQuick
import Quickshell
import Quickshell.Wayland
import "../kit"

// The one place where menus of the desktop open: the menu bar's, the Dock's, the desktop's. It covers the screen while one is
// open, so a click beside it closes it and nothing below gets that click.
PanelWindow {
    id: menus
    required property var look
    property string owner: ""             // who opened it
    property var place: null              // { x, y, up }: where it hangs
    property var items: []
    readonly property bool open: owner !== ""
    signal over(real x, real y)           // the pointer, for a menu bar that opens the neighbour
    signal beside(int way)
    signal closed(string owner)

    function show(who, what, at) { place = at; items = what; owner = who; sheet.open = false; sheet.open = true }
    function close() { if (!open) return; const was = owner; owner = ""; sheet.open = false; closed(was) }

    anchors { top: true; bottom: true; left: true; right: true }
    visible: open || sheet.there
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-menu"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    mask: Region { width: menus.open ? menus.width : 0; height: menus.open ? menus.height : 0 }
    BackgroundEffect.blurRegion: GlassArea { pane: sheet.pane; there: sheet.there; follow: [sheet.x, sheet.y, sheet.stretch] }

    MouseArea {
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onPressed: menus.close()
        onPositionChanged: m => menus.over(m.x, m.y)
    }
    MenuSheet {
        id: sheet
        look: menus.look
        items: menus.items
        most: menus.height - 60
        width: implicitWidth
        height: implicitHeight
        upwards: menus.place ? menus.place.up === true : false
        x: menus.place ? Math.max(6, Math.min(menus.width - width - 6, menus.place.x - (menus.place.centred ? width / 2 : 0))) : 0
        y: menus.place ? Math.max(6, Math.min(menus.height - height - 6, menus.place.y - (upwards ? height : 0))) : 0
        onChosen: item => { menus.close(); if (item.run) item.run() }
        onClosed: menus.close()
        onBeside: way => menus.beside(way)
    }
}
