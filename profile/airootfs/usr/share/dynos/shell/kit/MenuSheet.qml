pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner

// A menu, for the desktop, the Dock and all apps. It is born as a circle at the place that was clicked, becomes a rounded
// rectangle and goes back the same way (physics/Morph.qml). `items`: [{ label, key: "⌘N", glyph, checked, off: true, danger: true, line: true,
// heading: true, items: [...submenu], id }]. The one that is chosen comes back through `chosen`.
Item {
    id: sheet
    required property var look
    property var items: []
    property bool open: false
    property bool upwards: false          // hangs from its lower edge, as above the Dock
    property bool leftwards: false        // it opened to the left, and so do its submenus
    property int current: -1
    property MenuSheet sub: null
    property real most: 900               // height it may have
    property bool extra: false            // a submenu, see Pane
    property alias from: morph.from       // out of which it comes, seen from its upper left corner
    property alias seed: morph.size       // how large the circle is
    property alias morph: morph
    signal chosen(var item)
    signal closed()

    readonly property bool marks: items.some(i => i.checked !== undefined)
    readonly property bool glyphs: items.some(i => i.glyph)
    readonly property real wanted: Math.min(most, column.implicitHeight + 10)
    readonly property bool there: morph.there
    readonly property bool settled: open && morph.ink > 0.99 // before that a row is not yet where it will be
    function drop() { open = false; morph.drop() } // gone at once

    implicitWidth: Math.max(150, Math.min(420, column.wide + 24))
    implicitHeight: wanted
    visible: there

    Morph {
        id: morph
        open: sheet.open
        width: sheet.width
        height: sheet.height
        corner: Math.min(16, Corner.free(Math.min(width, height)))
        from: Qt.point(sheet.leftwards ? width : 0, sheet.upwards ? height : 0)
    }
    onOpenChanged: {
        if (open) current = -1            // what was chosen stays marked until it is gone
        if (sub) { sub.open = false; sub.destroy(400); sub = null }
        if (open) keys.forceActiveFocus()
    }

    // Its size is right at once, and not only when the next picture is drawn.
    function layOut() { column.fit(); column.forceLayout() }

    property alias pane: pane
    Pane { id: pane; x: morph.shape.x; y: morph.shape.y; width: morph.shape.width; height: morph.shape.height; look: sheet.look; extra: sheet.extra; radius: morph.shape.radius }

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
            y: 5 - flick.contentY + slide.value
            visible: row !== null
            color: row && sheet.items[sheet.current] && sheet.items[sheet.current].danger ? sheet.look.red : sheet.look.accent
            Body { id: slide; size: 30; material: Newton.GLASS; goal: light.row ? light.row.y : value }
            onVisibleChanged: if (visible && row) { slide.jump(row.y); slide.goal = Qt.binding(() => light.row ? light.row.y : slide.value) }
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
                    readonly property alias over: over
                        readonly property bool lit: sheet.current === index
                        readonly property bool off: modelData.off === true || modelData.heading === true
                        readonly property color ink: lit ? "#ffffff" : off ? sheet.look.quiet : modelData.danger ? sheet.look.red : sheet.look.text
                        width: column.width
                        height: modelData.line ? 11 : 24
                        readonly property real need: modelData.line ? 0 : label.x + label.implicitWidth + 28 + key.implicitWidth
                        onNeedChanged: Qt.callLater(column.fit)
                        Rectangle { visible: row.modelData.line === true; anchors { left: parent.left; right: parent.right; margins: 9; verticalCenter: parent.verticalCenter } height: 1; color: sheet.look.line }
                        Glyph { visible: row.modelData.checked === true; x: 6; anchors.verticalCenter: parent.verticalCenter; name: "check"; size: 13; line: 2.8; color: row.ink }
                        Glyph { id: mark; visible: !!row.modelData.glyph; x: sheet.marks ? 24 : 9; anchors.verticalCenter: parent.verticalCenter; name: row.modelData.glyph || ""; size: 15; line: 1.9; color: row.ink }
                        Text {
                            id: label
                            visible: !row.modelData.line
                            x: (sheet.marks ? 24 : 10) + (sheet.glyphs ? 23 : 0)
                            width: parent.width - x - key.implicitWidth - 16
                            elide: Text.ElideRight
                            anchors.verticalCenter: parent.verticalCenter
                            text: row.modelData.label || ""
                            color: row.ink
                            font { family: sheet.look.font; pixelSize: row.modelData.heading ? 11 : 13; weight: row.modelData.heading ? Font.DemiBold : Font.Normal }
                        }
                        Text {
                            id: key
                            anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
                            text: row.modelData.key || ""
                            color: row.lit ? "#ffffff" : sheet.look.quiet
                            font { family: sheet.look.font; pixelSize: 13 }
                            Glyph { visible: !!(row.modelData.items || row.modelData.load); anchors { right: parent.right; verticalCenter: parent.verticalCenter } name: "chevron-right"; size: 13; line: 2.4; color: row.ink }
                        }
                        HoverHandler { id: over; readonly property bool here: hovered && sheet.settled; onHereChanged: if (here && !row.modelData.line) { sheet.current = row.off ? -1 : row.index; wait.restart() } }
                        TapHandler { onTapped: if (sheet.settled) sheet.choose(row.index) }
                    }
                }
            }
        }
    }

    Timer { id: wait; interval: 130; onTriggered: if (sheet.open) sheet.unfold() }
    function unfold() {
        const it = items[current]
        if (sub) { sub.open = false; sub.destroy(400); sub = null }
        if (!it || it.off) return
        if (it.load) {                    // what it holds is known only when it opens
            const at = current
            return it.load(got => { if (sheet.current === at && sheet.open && sheet.items[at] === it) sheet.unroll(at, got.length ? got : [{ label: "Empty", off: true }]) })
        }
        if (it.items) unroll(current, it.items)
    }
    function unroll(at, list) {
        if (sub) { sub.open = false; sub.destroy(400) }
        const row = rows.itemAt(at)
        sub = Qt.createComponent("MenuSheet.qml").createObject(sheet.parent, { look: look, items: list, most: most, extra: true })
        const child = sub, top = sheet.y + row.y - flick.contentY, middle = top + row.height / 2 // its size is known only once it is laid out
        const hand = row.over.hovered ? row.mapToItem(sheet.parent, row.over.point.position.x, row.over.point.position.y) : null
        sub.width = Qt.binding(() => child.implicitWidth)
        sub.height = Qt.binding(() => child.implicitHeight)
        sub.leftwards = Qt.binding(() => sheet.leftwards || sheet.x + sheet.width - 6 + child.width > sheet.parent.width - 4) // to the left where there is no room at the right
        sub.x = Qt.binding(() => child.leftwards ? sheet.x - child.width + 6 : sheet.x + sheet.width - 6)
        sub.y = Qt.binding(() => Math.max(4, Math.min(sheet.parent.height - child.height - 4, top)))
        sub.from = Qt.binding(() => hand ? Qt.point(hand.x - child.x, hand.y - child.y) : Qt.point(child.leftwards ? child.width : 0, middle - child.y)) // out of the pointer, or of its row if that was chosen by a key
        sub.seed = row.height
        sub.chosen.connect(i => sheet.chosen(i))
        sub.closed.connect(() => { if (sheet.sub) { sheet.sub.open = false; keys.forceActiveFocus() } })
        sub.open = true
    }
    function choose(i) {
        const it = items[i]
        if (!it || it.line || it.off || it.heading) return
        current = i
        if (it.items || it.load) return unfold()
        chosen(it)
    }
    function walk(way) {
        for (let n = 0, i = current; n < items.length; ++n) {
            i = (i + way + items.length) % items.length
            if (i < 0) i = items.length - 1
            if (!items[i].line && !items[i].off && !items[i].heading) { current = i; break }
        }
    }
    Item {
        id: keys
        property string typed: ""
        Timer { id: forget; interval: 800; onTriggered: keys.typed = "" }
        Keys.onPressed: e => {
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
