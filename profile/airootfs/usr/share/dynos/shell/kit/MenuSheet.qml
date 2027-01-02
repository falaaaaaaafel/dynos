pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Morph.js" as Law
import "../look/Corner.js" as Corner
import "Place.js" as Place

// A menu, for the desktop, the Dock and all apps. It fades in on its way out of the place that was clicked
// and goes back the same way (physics/Morph.qml). `items`: [{ label, key: "⌘N", glyph, checked, off: true, danger: true, line: true,
// heading: true, items: [...submenu], id, option: {...} }] or { dots: [{ id, label, color, on }] }: a row of colors. The one that is chosen comes back
// through `chosen`. `option`: what it is instead for as long as ⌥ is held, as in the menus of a Mac.
Item {
    id: sheet
    required property var look
    property var items: []
    property bool open: false
    property bool upwards: false          // hangs from its lower edge, as above the Dock
    property bool leftwards: false        // it opened to the left, and so do its submenus
    property int current: -1
    property MenuSheet sub: null
    property int unrolled: -1             // the row that it belongs to
    property MenuSheet above: null        // the menu that this one is a submenu of
    property var room: null               // () => a panel of its own for a submenu (panels/Menus.qml): { ground, hold(sheet) }. Without one it lies beside this menu
                                          // With hang(rect of the row, left) it is a window, and the compositor finds its place (MenuPop.qml)
    property point spot: Qt.point(x, y)   // where it lies, seen from where its submenu lies
    property bool still: false            // the compositor moves it
    property bool once: false             // made for one use, and nobody else ends it: it does so itself when it is closed
    property real most: 900               // height it may have
    property bool extra: false            // a submenu, see Pane
    property bool option: false           // ⌥ is held
    function shownAs(item) { return item.option && option ? Object.assign({}, item, item.option) : item }
    readonly property alias corner: morph.corner
    property alias from: morph.from       // out of which it comes, seen from its upper left corner
    property alias seed: morph.size       // how large the circle is
    property alias morph: morph
    signal chosen(var item)
    signal closed()
    signal entered()                      // the pointer has come onto it

    readonly property bool marks: items.some(i => i.checked !== undefined)
    readonly property bool glyphs: items.some(i => i.glyph)
    readonly property real wanted: Math.min(most, column.implicitHeight + 10)
    readonly property bool there: morph.there
    readonly property bool settled: morph.near // before that a row is not yet where it will be
    function drop() { open = false; morph.drop() } // gone at once

    implicitWidth: Math.max(150, Math.min(420, column.wide + 24))
    implicitHeight: wanted
    visible: there

    Morph {
        id: morph
        open: sheet.open
        still: sheet.still
        width: sheet.width
        height: sheet.height
        corner: Math.min(sheet.still ? 12 : 16, Corner.free(Math.min(width, height))) // the compositor gives every menu of an app 12 (dynos/Corner.hpp)
        from: Qt.point(sheet.leftwards ? width : 0, sheet.upwards ? height : 0)
    }
    onOpenChanged: {
        if (open) { current = -1; option = false; awake = false; mark = null } // what was chosen stays marked until it is gone
        fold()
        if (open && !above) keys.forceActiveFocus() // the first menu hears the keys, and hands them on
    }
    onThereChanged: if (!there && !open && once) destroy()
    HoverHandler {
        onHoveredChanged: if (hovered) sheet.entered()
        onPointChanged: if (hovered) { if (!sheet.above) sheet.option = (point.modifiers & Qt.AltModifier) !== 0; sheet.follow(point.position, 3) } // ⌥ may have been held before the menu came
    }

    // What the pointer does here. A menu that comes up below it lights nothing and opens nothing until it moves. And on its way to an open
    // submenu it crosses other rows: as long as it goes there, the row of that submenu stays lit and the submenu open.
    property bool awake: false
    property int under: -1                // the row below it
    property bool aims: false
    property var mark: null               // where it was when it was last asked where it goes
    function follow(p, least) {
        if (!awake && Math.hypot(p.x - from.x, p.y - from.y) > 3) { awake = true; if (under >= 0) lights(under) }
        const from_ = mark || p
        if (mark && Math.hypot(p.x - mark.x, p.y - mark.y) < least) return
        mark = p
        const was = aims
        aims = sub !== null && sub.open && Place.aims(from_, p, sub.leftwards ? sub.spot.x + sub.width - spot.x : sub.spot.x - spot.x, sub.spot.y - spot.y, sub.spot.y - spot.y + sub.height)
        if (aims) patience.restart()
        else if (was) { patience.stop(); lights(under) }
    }
    function touch(i, p) { under = i; follow(p, 1); if (awake && !aims) lights(i) }
    function lights(i) {
        const it = items[i]
        if (!it || it.line) return
        current = it.off || it.heading || it.dots ? -1 : i
        wait.restart()
    }
    Timer { id: patience; interval: 250; onTriggered: { sheet.aims = false; sheet.lights(sheet.under) } } // it came to rest on its way

    // Its size is right at once, and not only when the next picture is drawn.
    function layOut() { column.fit(); column.forceLayout() }

    property alias pane: pane
    Pane { id: pane; x: morph.shape.x; y: morph.shape.y; width: morph.shape.width; height: morph.shape.height; look: sheet.look; extra: sheet.extra; radius: morph.shape.radius; opacity: morph.glass }

    Item {                                // what is on it
        id: inner
        width: sheet.width
        height: sheet.height
        opacity: morph.ink
        transform: morph.lay
        Rectangle {                           // the light that follows the pointer
            id: light
            readonly property Item row: sheet.current >= 0 ? rows.itemAt(sheet.current) : null
            x: 5
            width: parent.width - 10
            height: 24
            radius: Corner.inside(morph.corner, 5)
            y: 5 - flick.contentY + (row ? row.y : 0) // at once where the pointer is: a light that comes after it lies between two rows
            visible: row !== null
            color: row && sheet.items[sheet.current] && sheet.items[sheet.current].danger ? sheet.look.red : sheet.look.accent
        }

        Scroller { anchors.fill: flick; view: flick }
        Flickable {
            id: flick
            anchors { fill: parent; margins: 5 }
            contentHeight: column.implicitHeight
            clip: contentHeight > height + 1
            Column {
                id: column
                width: flick.width
                property real wide: 0
                function fit() { let w = 0; for (let i = 0; i < rows.count; ++i) w = Math.max(w, rows.itemAt(i) ? rows.itemAt(i).need : 0); wide = w }
                Repeater {
                    id: rows
                    model: sheet.items
                    Item {
                        id: row
                        required property var modelData
                        required property int index
                        readonly property var now: sheet.shownAs(modelData)
                        readonly property alias over: over
                        readonly property bool lit: sheet.current === index
                        readonly property bool off: modelData.off === true || modelData.heading === true
                        readonly property color ink: lit ? "#ffffff" : off ? sheet.look.quiet : now.danger ? sheet.look.red : sheet.look.text
                        width: column.width
                        height: modelData.line ? 11 : modelData.dots ? 32 : 24
                        readonly property real need: modelData.line ? 0 : modelData.dots ? modelData.dots.length * 24 + 14 : label.x + label.implicitWidth + 28 + key.implicitWidth
                        onNeedChanged: Qt.callLater(column.fit)
                        Rectangle { visible: row.modelData.line === true; anchors { left: parent.left; right: parent.right; margins: 9; verticalCenter: parent.verticalCenter } height: 1; color: sheet.look.line }
                        Loader {
                            active: !!row.modelData.dots
                            x: 7
                            anchors.verticalCenter: parent.verticalCenter
                            sourceComponent: Row {
                                Repeater {
                                    model: row.modelData.dots
                                    Item {
                                        id: dot
                                        required property var modelData
                                        width: 24
                                        height: 28
                                        Accessible.role: Accessible.CheckBox
                                        Accessible.name: modelData.label
                                        Accessible.checked: modelData.on
                                        Rectangle { anchors.centerIn: parent; width: near.hovered ? 20 : 16; height: width; radius: width / 2; color: dot.modelData.color }
                                        Glyph { visible: dot.modelData.on || near.hovered; anchors.centerIn: parent; name: dot.modelData.on ? near.hovered ? "x" : "check" : "plus"; size: 11; line: 3.2; color: "#ffffff" }
                                        HoverHandler { id: near }
                                        TapHandler { onTapped: if (sheet.settled) sheet.chosen(dot.modelData) }
                                    }
                                }
                            }
                        }
                        Loader { active: row.modelData.checked === true; x: 6; anchors.verticalCenter: parent.verticalCenter; sourceComponent: Glyph { name: "check"; size: 13; line: 2.8; color: row.ink } } // a picture that nobody sees would cost as much to make as one that is seen
                        Loader { id: mark; active: !!row.modelData.glyph; x: sheet.marks ? 24 : 9; anchors.verticalCenter: parent.verticalCenter; sourceComponent: Glyph { name: row.modelData.glyph || ""; size: 15; line: 1.9; color: row.ink } }
                        Text {
                            id: label
                            visible: !row.modelData.line
                            x: (sheet.marks ? 24 : 10) + (sheet.glyphs ? 23 : 0)
                            width: parent.width - x - key.implicitWidth - 16
                            elide: Text.ElideRight
                            anchors.verticalCenter: parent.verticalCenter
                            textFormat: Text.PlainText
                            text: row.now.label || ""
                            color: row.ink
                            font { family: sheet.look.font; pixelSize: row.modelData.heading ? 11 : 13; weight: row.modelData.heading ? Font.DemiBold : Font.Normal }
                        }
                        Text {
                            id: key
                            anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
                            textFormat: Text.PlainText
                            text: row.modelData.key || ""
                            color: row.lit ? "#ffffff" : sheet.look.quiet
                            font { family: sheet.look.font; pixelSize: 13 }
                            Loader { active: !!(row.modelData.items || row.modelData.load); anchors { right: parent.right; verticalCenter: parent.verticalCenter } sourceComponent: Glyph { name: "chevron-right"; size: 13; line: 2.4; color: row.ink } }
                        }
                        HoverHandler {
                            id: over
                            readonly property bool here: hovered && sheet.settled
                            onHereChanged: if (here) { const p = row.mapToItem(sheet, point.position); sheet.touch(row.index, Qt.point(p.x, p.y)) } else if (sheet.under === row.index) sheet.under = -1
                        }
                        TapHandler { onTapped: if (sheet.settled) sheet.choose(row.index) }
                    }
                }
            }
        }
    }

    Timer { id: wait; interval: 60; onTriggered: if (sheet.open) sheet.unfold() }
    function unfold() {
        if (sub && sub.open && unrolled === current) return // it is open already: a pointer that trembles does not begin it anew
        const it = items[current]
        fold()
        if (!it || it.off) return
        if (it.load) {                    // what it holds is known only when it opens
            const at = current
            return it.load(got => { if (sheet.current === at && sheet.open && sheet.items[at] === it) sheet.unroll(at, got.length ? got : [{ label: "Empty", off: true }]) })
        }
        if (it.items) unroll(current, it.items)
    }
    function fold() { wait.stop(); patience.stop(); aims = false; unrolled = -1; if (sub) { sub.open = false; sub = null } }
    function unroll(at, list) {
        fold()
        const row = rows.itemAt(at), own = room ? room() : null
        const hangs = own !== null && own.hang !== undefined
        sub = Qt.createComponent("MenuSheet.qml").createObject(own ? own.ground : sheet.parent, { look: look, items: list, most: most, extra: !own, room: room, above: sheet, once: !own, still: hangs })
        unrolled = at
        const child = sub, top = sheet.y + row.y - flick.contentY, middle = top + row.height / 2 // its size is known only once it is laid out
        const hand = row.over.hovered ? row.mapToItem(sheet.parent, row.over.point.position.x, row.over.point.position.y) : null
        sub.option = Qt.binding(() => sheet.option)
        sub.width = Qt.binding(() => child.implicitWidth)
        sub.height = Qt.binding(() => child.implicitHeight)
        if (!hangs) {                     // its first row lies beside this one
            sub.leftwards = Qt.binding(() => Place.leftOf(sheet.x + 6, sheet.x + sheet.width - 6, child.width, sheet.parent.width, 4, sheet.leftwards))
            sub.x = Qt.binding(() => child.leftwards ? sheet.x - child.width + 6 : sheet.x + sheet.width - 6)
            sub.y = Qt.binding(() => Math.max(4, Math.min(sheet.parent.height - child.height - 4, top)))
            sub.from = Qt.binding(() => { const p = Law.beside(child, (hand ? hand.y : middle) - child.y, child.leftwards, 6); return Qt.point(p.x, p.y) }) // out of the edge of this menu, where the pointer is or its row
        }
        sub.seed = row.height
        sub.chosen.connect(i => sheet.chosen(i))
        sub.closed.connect(() => sheet.fold())
        sub.entered.connect(() => { if (sheet.sub !== child) return; wait.stop(); patience.stop(); sheet.aims = false; sheet.current = sheet.unrolled }) // whatever row was crossed on the way to it
        sub.layOut()
        if (own) own.hold(sub)
        if (hangs) own.hang(Qt.rect(6, row.y - flick.contentY, sheet.width - 12, row.height), sheet.leftwards, sheet)
        sub.open = true
    }
    function choose(i) {
        const it = items[i]
        if (!it || it.line || it.dots || it.off || it.heading) return
        current = i
        if (it.items || it.load) return unfold()
        chosen(shownAs(it))
    }
    function walk(way) {
        for (let n = 0, i = current; n < items.length; ++n) {
            i = i < 0 && way < 0 ? items.length - 1 : (i + way + items.length) % items.length // up from nowhere: the last one
            if (!items[i].line && !items[i].dots && !items[i].off && !items[i].heading) { current = i; break }
        }
    }
    // The menu that opened last has the keys. But Escape is for all of them: one may have opened only because the pointer rests there.
    function press(e) { if (e.key === Qt.Key_Alt) option = true; else if (sub && sub.open && e.key !== Qt.Key_Escape) sub.press(e); else keys.hear(e) }
    function release(e) { if (e.key === Qt.Key_Alt) option = false }
    Item {
        id: keys
        property string typed: ""
        Timer { id: forget; interval: 800; onTriggered: keys.typed = "" }
        Keys.onPressed: e => sheet.press(e)
        Keys.onReleased: e => sheet.release(e)
        function hear(e) {
            e.accepted = true
            if (e.key === Qt.Key_Down) sheet.walk(1)
            else if (e.key === Qt.Key_Up) sheet.walk(-1)
            else if (e.key === Qt.Key_Escape) sheet.closed()
            else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space && keys.typed === "") sheet.choose(sheet.current)
            else if (e.key === Qt.Key_Right) { sheet.unfold(); if (sheet.sub) sheet.sub.walk(1) }
            else if (e.key === Qt.Key_Left) sheet.closed()
            else if (e.text) {            // the first letters of a name
                keys.typed += e.text.toLowerCase()
                forget.restart()
                const at = sheet.items.findIndex(i => !i.off && !i.line && !i.heading && (i.label || "").toLowerCase().startsWith(keys.typed))
                if (at >= 0) sheet.current = at
            } else e.accepted = false
        }
    }
}
