pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Below the files, if the View menu says so: the way to what is chosen, and how many there are with how large they are shown. The
// corners of the window come in here, so nothing lies in them.
Item {
    id: foot
    required property var look
    required property var space
    property bool atLeft: true              // its lower left corner is the window's
    property bool atRight: true
    readonly property var pane: space.pane
    readonly property real inset: Corner.PAD
    readonly property bool ways: space.prefs.pathBar === true
    readonly property bool counts: space.prefs.statusBar === true
    readonly property var way: {
        if (!ways || !pane || !pane.list || !pane.list.folder) return []
        space.turn
        const e = pane.list.picks === 1 && pane.list.current >= 0 ? pane.list.get(pane.list.current) : null
        return space.vault.way(pane.list.folder).concat(e && e.path ? [e] : [])
    }

    visible: ways || counts
    implicitHeight: (ways ? Corner.STRIP : 0) + (counts ? Corner.STRIP : 0)
    function target(x, y) {
        for (let i = 0; i < crumbs.count; ++i) { const c = crumbs.itemAt(i), p = c.mapFromItem(foot, x, y); if (c.folder && p.x >= 0 && p.x < c.width && p.y >= 0 && p.y < c.height) return { path: c.modelData.path, item: c, name: c.modelData.name } }
        return null
    }
    Rectangle { anchors.fill: parent; color: foot.look.dark ? "#1e1e20" : "#ffffff" }
    Item {
        id: path
        clip: true
        visible: foot.ways
        anchors { left: parent.left; leftMargin: foot.inset; right: parent.right; rightMargin: foot.inset }
        height: Corner.STRIP
        Row {
            // The end of a long way matters more than its beginning.
            x: Math.min(0, path.width - width)
            height: parent.height
            Repeater {
                id: crumbs
                model: foot.way
                Item {
                    id: crumb
                    required property var modelData
                    required property int index
                    readonly property bool folder: modelData.folder !== false
                    readonly property bool aimed: foot.space.hand !== null && foot.space.hand.over !== null && foot.space.hand.over.item === crumb
                    function receive(momentum) {}
                    width: word.x + word.width + 6
                    height: parent.height
                    Glyph { visible: crumb.index > 0; x: 0; anchors.verticalCenter: parent.verticalCenter; name: "chevron-right"; size: 10; line: 2.6; color: foot.look.quiet }
                    FileIcon { id: icon; x: crumb.index ? 16 : 0; anchors.verticalCenter: parent.verticalCenter; size: 16; look: foot.look; home: foot.space.vault.home; entry: crumb.modelData.kindText ? crumb.modelData : foot.space.vault.entry(crumb.modelData.path) }
                    Text { id: word; x: icon.x + 21; width: Math.min(implicitWidth, 170); elide: Text.ElideMiddle; anchors.verticalCenter: parent.verticalCenter; textFormat: Text.PlainText; text: crumb.modelData.name; color: over.hovered || crumb.aimed ? foot.look.text : foot.look.quiet; font { family: foot.look.font; pixelSize: 12; underline: crumb.aimed } }
                    HoverHandler { id: over }
                    TapHandler { onDoubleTapped: if (crumb.folder) foot.space.run("go:" + crumb.modelData.path); else foot.space.run("open") }
                }
            }
        }
    }
    Rectangle { width: parent.width; height: 1; color: foot.look.line }
    Item {
        visible: foot.counts
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: Corner.STRIP
        Rectangle { visible: foot.ways; width: parent.width; height: 1; color: foot.look.line }
        Text {
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * (foot.inset + (size.visible ? size.width + 14 : 0)))
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: foot.counts && foot.pane && foot.pane.list ? (foot.space.turn, foot.pane.list.summary()) : ""
            color: foot.look.quiet
            font { family: foot.look.font; pixelSize: 11; features: ({ tnum: 1 }) }
        }
        Slide {
            id: size
            visible: foot.pane !== null && foot.pane.view === "icons" && foot.width > 360
            anchors { right: parent.right; rightMargin: foot.inset; verticalCenter: parent.verticalCenter }
            look: foot.look
            width: 90
            from: 32
            to: 256
            value: foot.pane ? foot.pane.options.size || 64 : 64
            step: 16
            name: "Size of the icons"
            onMoved: v => foot.space.change({ size: Math.round(v) })
        }
    }
}
