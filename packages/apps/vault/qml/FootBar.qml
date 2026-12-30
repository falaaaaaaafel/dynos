pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Below the files: the way to this folder, how many there are, and how large they are shown. The corners of the window
// come in here, so nothing lies in them.
Item {
    id: foot
    required property var look
    required property var space
    property bool atLeft: true              // its lower left corner is the window's
    property bool atRight: true
    readonly property var pane: space.pane
    readonly property real inset: Math.max(12, Corner.inset(Corner.ofWindow(400), 8))
    readonly property var way: pane && pane.list && pane.list.folder ? space.vault.way(pane.list.folder) : []

    implicitHeight: 30
    function target(x, y) {
        for (let i = 0; i < crumbs.count; ++i) { const c = crumbs.itemAt(i), p = c.mapFromItem(foot, x, y); if (p.x >= 0 && p.x < c.width && p.y >= 0 && p.y < c.height) return { path: c.modelData.path, item: c, name: c.modelData.name } }
        return null
    }
    Rectangle { width: parent.width; height: 1; color: foot.look.line }
    Item {
        id: path
        clip: true
        visible: foot.width > 420
        anchors { left: parent.left; leftMargin: foot.atLeft ? foot.inset : 12; right: words.left; rightMargin: 12; top: parent.top; bottom: parent.bottom }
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
                    readonly property bool aimed: foot.space.hand !== null && foot.space.hand.over !== null && foot.space.hand.over.item === crumb
                    function receive(momentum) {}
                    width: word.x + word.width + 6
                    height: parent.height
                    Glyph { visible: crumb.index > 0; x: 0; anchors.verticalCenter: parent.verticalCenter; name: "chevron-right"; size: 11; line: 2.4; color: foot.look.quiet }
                    Text { id: word; x: crumb.index ? 15 : 0; width: Math.min(implicitWidth, 170); elide: Text.ElideMiddle; anchors.verticalCenter: parent.verticalCenter; text: crumb.modelData.name; color: over.hovered || crumb.aimed || crumb.index === foot.way.length - 1 ? foot.look.text : foot.look.quiet; font { family: foot.look.font; pixelSize: 11; underline: crumb.aimed } }
                    HoverHandler { id: over }
                    TapHandler { onTapped: foot.space.run("go:" + crumb.modelData.path) }
                }
            }
        }
    }
    Text {
        id: words
        anchors { verticalCenter: parent.verticalCenter; right: size.visible ? size.left : parent.right; rightMargin: size.visible ? 14 : foot.atRight ? foot.inset : 12 }
        text: foot.pane && foot.pane.list ? (foot.space.turn, foot.pane.list.summary()) : ""
        color: foot.look.quiet
        font { family: foot.look.font; pixelSize: 11; features: ({ tnum: 1 }) }
    }
    Slide {
        id: size
        visible: foot.pane !== null && foot.pane.view === "icons" && foot.width > 300
        anchors { right: parent.right; rightMargin: foot.atRight ? foot.inset : 12; verticalCenter: parent.verticalCenter }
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
