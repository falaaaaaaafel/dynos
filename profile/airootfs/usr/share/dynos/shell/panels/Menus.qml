import QtQuick
import Quickshell
import Quickshell.Wayland
import "../kit"
import "Reach.js" as Reach
import "../kit/Place.js" as Place

// The one place where menus of the desktop open: the Dock's, the desktop's. Those of apps are in the island (desktop/MenuServer.qml).
// A click beside one closes it, and nothing below gets that click. The other button also opens the menu of what lies there (`again`).
//
// Every menu and every submenu lies on a panel of its own, so the compositor draws the same glass for all of them. A menu that opens
// while another is still on its way out takes the next panel: the old one closes as always, and nothing is ever gone at once.
Scope {
    id: menus
    required property var look
    property var screen
    property string owner: ""             // who opened it
    property MenuSheet sheet: null        // the menu itself; its submenus are its `sub`
    readonly property bool open: owner !== ""
    readonly property var items: open ? sheet.items : [] // for `ipc call desktop state`
    readonly property var whole: screen ? { width: screen.width, height: screen.height } : { width: 1440, height: 900 }
    property var area: ({ x: 0, y: 0, width: 1, height: 1 }) // of the screen, for the menu
    signal gone(string owner)
    signal again(real x, real y)          // on the screen

    // at: { x, y, up, centred }: where it hangs, on the screen; hand: { x, y } of the pointer, if that is elsewhere. All of it is laid out
    // before the panel is shown, so the panel has its size and its place from the first picture on.
    function show(who, what, at) {
        close()
        const leaf = free()
        sheet = first.createObject(leaf.ground, { look: look, items: what, place: at })
        sheet.layOut()
        leaf.hold(sheet)
        area = leaf.area
        owner = who
        sheet.open = true
    }
    function close() { if (!open) return; const was = owner; owner = ""; sheet.open = false; gone(was) }
    function beside(button, x, y) { close(); if (button === Qt.RightButton) again(x, y) }

    // A panel with nothing on it, or the one whose menu has gone furthest on its way out.
    readonly property var leaves: [one, two, three]
    function free() {
        const leaf = leaves.find(l => !l.held) || leaves.filter(l => !l.held.open).sort((a, b) => a.held.morph.value - b.held.morph.value)[0] || leaves[2]
        leaf.clear()
        return leaf
    }

    Component {
        id: first
        MenuSheet {
            id: menu
            property var place
            readonly property var hand: place.hand || place
            room: () => menus.free()
            most: menus.whole.height - 60
            width: implicitWidth
            height: implicitHeight
            upwards: place.up === true
            from: Qt.point(hand.x - x, hand.y - y) // out of the pointer
            x: place.centred ? Math.round(Math.max(6, Math.min(menus.whole.width - width - 6, place.x - width / 2))) : Place.across(place.x, width, menus.whole.width, 6, false)
            y: Place.down(place.y, height, menus.whole.height, 6, upwards, 0)
            onChosen: item => { if (menus.sheet === menu) menus.close(); if (item.run) item.run() }
            onClosed: if (menus.sheet === menu) menus.close()
        }
    }

    Beside {
        screen: menus.screen
        visible: menus.open
        hole: Qt.rect(menus.area.x, menus.area.y, menus.area.width, menus.area.height)
        WlrLayershell.namespace: "dynos-menu-beside"
        onClicked: (button, x, y) => menus.beside(button, x, y)
    }

    component Leaf: Stage {
        id: leaf
        property MenuSheet held: null
        property alias ground: ground
        // As large as the menu, the circle that it comes out of, and their shadow.
        function hold(sheet) {
            const half = sheet.seed / 2, x = sheet.x + sheet.from.x, y = sheet.y + sheet.from.y
            area = Reach.panel({ left: Math.min(sheet.x, x - half), top: Math.min(sheet.y, y - half), right: Math.max(sheet.x + sheet.width, x + half), bottom: Math.max(sheet.y + sheet.height, y + half) }, menus.whole)
            held = sheet
        }
        screen: menus.screen
        area: ({ x: 0, y: 0, width: 1, height: 1 })
        open: held !== null && held.open
        there: held !== null && held.there // until it is a circle again, and gone
        keys: open && held.above === null
        // The rows beside a submenu belong to the menu below.
        takes: held && held.above ? Qt.rect(held.x - area.x, held.y - area.y, held.width, held.height) : Qt.rect(0, 0, width, height)
        function clear() { const old = held; held = null; if (old) old.destroy() }
        Connections { target: leaf.held; function onThereChanged() { if (!leaf.held.there && !leaf.held.open) Qt.callLater(leaf.clear) } }
        WlrLayershell.namespace: "dynos-menu"
        BackgroundEffect.blurRegion: GlassArea { pane: leaf.held ? leaf.held.pane : null }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: m => menus.beside(m.button, m.x + leaf.area.x, m.y + leaf.area.y) }
        Item {                            // the whole screen, of which the panel shows a part
            id: ground
            x: -leaf.area.x
            y: -leaf.area.y
            width: menus.whole.width
            height: menus.whole.height
        }
    }
    Leaf { id: one }
    Leaf { id: two }
    Leaf { id: three }
}
