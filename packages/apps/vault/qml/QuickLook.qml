import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// Space shows what is in a file without opening it. It grows out of the file's picture and goes back there. The arrows
// go on to the next one, for the list below keeps the keys.
Item {
    id: quick
    required property var look
    required property var space
    property bool open: false
    property var from: Qt.rect(0, 0, 0, 0) // the picture of the file, in our coordinates
    readonly property var details: space.vault.details()
    readonly property var list: space.pane ? space.pane.list : null
    readonly property var entry: details.entry || {}
    Component.onDestruction: details.close() // else a large folder is measured to the end for nobody
    readonly property bool there: grow.value > 0.01

    anchors.fill: parent
    visible: there
    function show(rect) { from = rect; open = true; load() }
    function hide() { open = false }
    function load() { const e = list && list.current >= 0 ? list.get(list.current) : null; if (e && e.path) details.open(e.path, look.dark); else hide() }
    onThereChanged: if (!there) details.close()
    Connections { target: quick.open ? quick.list : null; function onPicksChanged() { soon.restart() } }
    Timer { id: soon; interval: 60; onTriggered: if (quick.open) quick.load() }

    Body { id: grow; size: 200; material: quick.open ? Newton.GLASS : Newton.STEEL; fine: 0.001; goal: quick.open ? 1 : 0 }
    MouseArea { anchors.fill: parent; enabled: quick.open; onClicked: quick.hide(); onWheel: w => w.accepted = true }
    Rectangle { anchors.fill: parent; color: "#000000"; opacity: 0.12 * Math.min(1, grow.value) }
    Item {
        id: card
        // As large as the window lets it, in the shape of what it shows.
        readonly property real most: Math.min(quick.width - 32, 1100)
        readonly property real high: Math.min(quick.height - 72, 900) - 48
        readonly property real ratio: quick.details.ratio > 0 ? quick.details.ratio : quick.details.view === "text" || quick.details.view === "archive" ? 0.9 : 1.3
        readonly property real wide: Math.max(Math.min(320, most), Math.min(most, high * ratio + 24, quick.details.view === "folder" || quick.details.view === "none" ? 460 : most))
        readonly property real tall: Math.min(high, Math.max(180, (wide - 24) / ratio)) + 48 + (facts.visible ? facts.height + 10 : 0)
        width: wide
        height: Math.min(tall, quick.height - 40)
        x: (quick.width - width) / 2 + (quick.from.x + quick.from.width / 2 - quick.width / 2) * (1 - grow.value)
        y: (quick.height - height) / 2 + 12 + (quick.from.y + quick.from.height / 2 - quick.height / 2) * (1 - grow.value)
        scale: Math.max(0.02, quick.from.width / Math.max(1, width) + (1 - quick.from.width / Math.max(1, width)) * grow.value)
        opacity: Math.min(1, grow.value * 2)
        MouseArea { anchors.fill: parent }
        Pane { id: pane; anchors.fill: parent; look: quick.look; radius: Corner.free(Math.min(parent.width, parent.height)); clear: 0.5 }
        GlassButton { id: shut; x: 8; y: 8; look: quick.look; flat: true; glyph: "x"; hint: "Close"; onClicked: quick.hide() }
        Text { anchors { left: shut.right; right: act.left; margins: 8; verticalCenter: shut.verticalCenter } text: quick.entry.name || ""; elide: Text.ElideMiddle; color: quick.look.text; font { family: quick.look.font; pixelSize: 14; weight: Font.DemiBold } }
        GlassButton { id: act; anchors { right: parent.right; rightMargin: 8 } y: 8; look: quick.look; text: "Open"; onClicked: { quick.hide(); quick.space.run("open") } }
        Preview {
            anchors { left: parent.left; right: parent.right; top: shut.bottom; bottom: facts.visible ? facts.top : parent.bottom; margins: 12; topMargin: 8 }
            look: quick.look
            details: quick.details
            home: quick.space.vault.home
            corner: Corner.inside(pane.corner, 12)
            onWanted: quick.space.run("open")
        }
        Column {
            id: facts
            visible: ["folder", "none", "sound"].indexOf(quick.details.view) >= 0
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 16 }
            spacing: 4
            Repeater {
                model: [{ label: "Kind", value: quick.entry.kindText || "" }, { label: "Size", value: quick.details.sizeText || "" }, { label: "Modified", value: quick.entry.dateText || "" }].concat(quick.details.facts || [])
                Fact { required property var modelData; width: facts.width; look: quick.look; label: modelData.label; value: modelData.value }
            }
        }
    }
}
