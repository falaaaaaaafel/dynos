import QtQuick
import QtQuick.Window
import "../look"
import "Place.js" as Place

// The menus of a window of an app, one at a time: MenuLayer { parent: frame; anchors.fill: parent; look: frame.sheetLook }.
// A menu opens where the pointer is and may reach over the edges of the window (MenuPop.qml). Where that cannot be it stays in the window.
// Each one is made when it opens: the one before it goes out where it was.
Item {
    id: host
    required property var look
    property var then: null               // (id, item) => …, for what is chosen
    property MenuSheet sheet: null
    readonly property bool open: sheet !== null && sheet.open
    readonly property bool there: within > 0 // one is seen in the window itself: its glass needs a picture of what is behind it
    property int within: 0
    readonly property var items: open ? sheet.items : []
    property bool apart: false            // menus are windows of their own
    z: 10
    signal ended()

    // x, y: in this layer. how: { left: true } hangs to the left of that place, { up: true } above it, { past: 30 } or that much below it where there is no room.
    function show(items, x, y, then, how) {
        if (!items.length) return
        if (open) sheet.open = false
        how = how || {}
        host.then = then
        apart = typeof desk !== "undefined" && desk !== null && desk.hangs !== undefined && desk.hangs()
        if (apart) {
            const pop = window.createObject(host, { host: host, up: how.up === true })
            sheet = menu.createObject(pop.ground, { look: plain, items: items, still: true, most: Screen.height - 60, room: () => window.createObject(host, { host: host }) })
            sheet.layOut()
            pop.hold(sheet)
            sheet.open = true
            const p = host.mapToItem(null, x, y)
            pop.hang(Qt.rect(p.x, p.y, 1, how.past || 1), how.left === true, null)
            keys.forceActiveFocus()       // the window keeps the keys
        } else {
            sheet = menu.createObject(host, { look: host.look, items: items, most: host.height - 16, upwards: how.up === true, at: Qt.point(x, y), how: how })
            sheet.layOut()
            sheet.open = true
        }
    }
    function below(item, items, then) { const p = item.mapToItem(host, 0, item.height + 6); show(items, p.x, p.y, then) }
    function end() { if (!open) return; sheet.open = false; ended() }

    // The compositor makes the glass of a window, light or dark as all of the desktop: over a film too, whose own bars are always dark.
    readonly property Look plain: Look { dark: host.apart ? desk.dark : host.look.dark; accent: host.look.accent; solid: host.look.solid }
    Component { id: window; MenuPop { onDismissed: if (host.open) host.end() } }
    Component {
        id: menu
        MenuSheet {
            id: one
            property point at
            property var how: ({})
            once: !still
            width: implicitWidth
            height: implicitHeight
            x: still ? 0 : Place.across(at.x, width, host.width, 8, how.left === true)
            y: still ? 0 : Place.down(at.y, height, host.height, 8, upwards, how.past || 0)
            from: still ? Qt.point(-9, -9) : Qt.point(Math.max(0, Math.min(width, at.x - x)), Math.max(0, Math.min(height, at.y - y))) // out of the pointer
            readonly property bool drawn: there && !still
            onDrawnChanged: host.within += drawn ? 1 : -1
            onChosen: item => { if (host.sheet !== one) return; const then = host.then; host.end(); if (then && (item.id !== undefined || item.act)) then(item.id, item) }
            onClosed: if (host.sheet === one) host.end()
        }
    }
    Item { id: keys; Keys.onPressed: e => { if (host.open) host.sheet.press(e) } Keys.onReleased: e => { if (host.open) host.sheet.release(e) } }

    // A click beside the menu closes it and does nothing else. But the other button also opens the menu of what lies there, as on a Mac.
    PointHandler { enabled: host.open; acceptedButtons: Qt.RightButton; onActiveChanged: if (active && host.open && !host.over(point.position)) host.end() }
    function over(p) { for (let s = sheet; s && !s.still; s = s.sub) if (p.x >= s.x && p.y >= s.y && p.x < s.x + s.width && p.y < s.y + s.height) return true; return false }
    Shield { anchors.fill: parent; z: -1; visible: host.open; but: Qt.RightButton; onTouched: host.end() }
}
