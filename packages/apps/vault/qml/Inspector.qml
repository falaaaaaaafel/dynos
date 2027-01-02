pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner
import "Menus.js" as Menus

// The preview at the right of the files: what is chosen, or this folder, with what there is to say about it. Everything about one file is
// in a window of its own (InfoWindow).
Item {
    id: panel
    required property var look
    required property var space
    property bool all: false              // also what few want to know
    readonly property var list: space.pane ? space.pane.list : null
    readonly property var details: space.vault.details()
    readonly property var entry: details.entry || {}
    Component.onDestruction: details.close() // else a large folder is measured to the end for nobody
    readonly property string path: { space.turn; return !list ? "" : list.picks === 1 && list.current >= 0 ? list.get(list.current).path || "" : list.picks ? "" : list.folder }

    onPathChanged: soon.restart()
    Connections { target: panel.space; function onChangedFiles() { soon.restart() } }
    Timer { id: soon; interval: 60; running: true; onTriggered: if (panel.path) panel.details.open(panel.path, panel.look.dark); else panel.details.close() }

    component Words: Text { textFormat: Text.PlainText; width: parent.width; elide: Text.ElideRight; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 13 } }

    Rectangle { anchors.fill: parent; color: panel.look.dark ? "#1e1e20" : "#ffffff" }
    Rectangle { width: 1; height: parent.height; color: panel.look.line }
    Words { visible: panel.path === ""; anchors.centerIn: parent; horizontalAlignment: Text.AlignHCenter; text: panel.list && panel.list.picks ? panel.list.picks + " items" : "Nothing chosen" }
    Flickable {
        id: view
        visible: panel.path !== "" && panel.entry.path !== undefined
        anchors { fill: parent; leftMargin: 1; bottomMargin: deeds.visible ? deeds.height + 2 * Corner.PLATE : 0 }
        topMargin: panel.space.frame.barHeight
        contentHeight: column.height + 2 * Corner.PAD
        clip: true
        Column {
            id: column
            x: Corner.PAD
            y: Corner.PAD
            width: view.width - 2 * Corner.PAD
            spacing: 6
            Preview { width: parent.width; height: Math.min(260, Math.max(120, width / Math.max(0.8, panel.details.ratio || 1.2))); look: panel.look; details: panel.details; home: panel.space.vault.home; onWanted: panel.space.run("open") }
            Words { topPadding: 8; text: panel.entry.name || ""; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; maximumLineCount: 3; color: panel.look.text; font.weight: Font.DemiBold }
            Words { text: [panel.entry.kindText, panel.details.sizeText].filter(t => t).join(" – ") }
            Item {
                width: parent.width
                height: 28
                Words { anchors.bottom: parent.bottom; text: "Information"; color: panel.look.text; font.weight: Font.DemiBold }
                Text { anchors { right: parent.right; bottom: parent.bottom } text: panel.all ? "Show Less" : "Show More"; color: panel.look.accent; font { family: panel.look.font; pixelSize: 12 } TapHandler { onTapped: panel.all = !panel.all } }
            }
            Repeater {
                model: !panel.entry.path ? [] : [{ label: "Created", value: panel.entry.createdText }, { label: "Modified", value: panel.entry.dateText }].concat(panel.details.facts || [], panel.all ? [{ label: "Where", value: panel.path.slice(0, panel.path.lastIndexOf("/")) || "/" }, { label: "Owner", value: panel.details.owner || "–" }] : [])
                Fact { required property var modelData; lined: true; width: column.width; look: panel.look; label: modelData.label; value: modelData.value }
            }
            Words { topPadding: 8; text: "Tags"; color: panel.look.text; font.weight: Font.DemiBold }
            Dots { look: panel.look; colors: panel.space.vault.colours(); on: panel.entry.tags || []; onTurned: (name, on) => panel.space.tag(name, [panel.path], on) }
        }
    }
    Scroller { anchors.fill: view; view: view }
    Row {                                 // what can be done with it at once
        id: deeds
        readonly property var list: Menus.quick(panel.space.now).filter(i => i.id).slice(0, 2)
        visible: list.length > 0 && panel.path !== ""
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: Corner.PAD }
        spacing: 8
        Repeater { model: deeds.list; GlassButton { required property var modelData; look: panel.look; flat: true; text: modelData.label; onClicked: panel.space.run(modelData.id); Rectangle { z: -1; anchors.fill: parent; radius: height / 2; color: panel.look.chosen } } }
    }
}
