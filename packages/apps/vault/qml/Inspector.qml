pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Everything about the file that is chosen, or about this folder: to read, and what of it can be changed.
Item {
    id: panel
    required property var look
    required property var space
    readonly property var list: space.pane ? space.pane.list : null
    readonly property var details: space.vault.details()
    readonly property var entry: details.entry || {}
    Component.onDestruction: details.close() // else a large folder is measured to the end for nobody
    readonly property string path: { space.turn; return !list ? "" : list.picks === 1 && list.current >= 0 ? list.get(list.current).path || "" : list.picks ? "" : list.folder }
    readonly property var bits: [["Owner", 6], ["Group", 3], ["Others", 0]]
    readonly property var rights: [["Read", 4], ["Write", 2], [entry.folder ? "Enter" : "Run", 1]]

    onPathChanged: soon.restart()
    Connections { target: panel.space; function onChangedFiles() { soon.restart() } }
    Timer { id: soon; interval: 60; running: true; onTriggered: if (panel.path) panel.details.open(panel.path, panel.look.dark, false); else panel.details.close() }

    component Title: Text { topPadding: 8; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; weight: Font.DemiBold } }

    Rectangle { anchors.fill: parent; color: panel.look.dark ? "#1e1e20" : "#ffffff" }
    Rectangle { width: 1; height: parent.height; color: panel.look.line }
    Text { visible: panel.path === ""; anchors.centerIn: parent; text: panel.list && panel.list.picks ? panel.list.picks + " items" : "Nothing chosen"; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 13 } }
    Flickable {
        id: view
        visible: panel.path !== "" && panel.entry.path !== undefined
        anchors { fill: parent; leftMargin: 1 }
        topMargin: panel.space.above
        contentHeight: column.height + 2 * Corner.PAD
        clip: true
        Column {
            id: column
            x: Corner.PAD
            y: Corner.PAD
            width: view.width - 2 * Corner.PAD
            spacing: 7
            FileIcon { anchors.horizontalCenter: parent.horizontalCenter; size: 96; entry: panel.entry.path ? panel.entry : null; look: panel.look; home: panel.space.vault.home }
            Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; maximumLineCount: 3; elide: Text.ElideRight; text: panel.entry.name || ""; color: panel.look.text; font { family: panel.look.font; pixelSize: 14; weight: Font.DemiBold } bottomPadding: 4 }
            Repeater {
                model: !panel.entry.path ? [] : [{ label: "Kind", value: panel.entry.kindText }, { label: "Size", value: panel.details.sizeText || "–" }, { label: "Where", value: panel.path.slice(0, panel.path.lastIndexOf("/")) || "/" }, { label: "Created", value: panel.entry.createdText }, { label: "Modified", value: panel.entry.dateText }].concat(panel.details.facts || [])
                Fact { required property var modelData; width: column.width; look: panel.look; label: modelData.label; value: modelData.value }
            }
            Title { text: "Tags" }
            Row {
                spacing: 7
                Repeater {
                    model: panel.space.vault.colours()
                    Rectangle {
                        id: dot
                        required property var modelData
                        readonly property bool on: (panel.entry.tags || []).indexOf(modelData.name) >= 0
                        width: 20
                        height: 20
                        radius: width / 2
                        color: modelData.colour
                        border { width: activeFocus ? 2 : 1; color: activeFocus ? panel.look.accent : panel.look.line }
                        activeFocusOnTab: true
                        Accessible.role: Accessible.CheckBox
                        Accessible.name: modelData.name
                        Accessible.checked: on
                        Keys.onSpacePressed: panel.space.tag(modelData.name, [panel.path], !on)
                        Glyph { visible: dot.on; anchors.centerIn: parent; name: "check"; size: 13; line: 3; color: "#ffffff" }
                        TapHandler { onTapped: panel.space.tag(dot.modelData.name, [panel.path], !dot.on) }
                    }
                }
            }
            Title { visible: panel.details.mode >= 0; text: "Permissions of " + (panel.details.owner || "–") }
            Row {
                visible: panel.details.mode >= 0
                x: 58
                Repeater { model: panel.rights; Text { required property var modelData; width: (column.width - 58) / 3; text: modelData[0]; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11 } } }
            }
            Repeater {
                model: panel.details.mode >= 0 ? panel.bits : []
                Row {
                    id: who
                    required property var modelData
                    Text { width: 58; anchors.verticalCenter: parent.verticalCenter; text: who.modelData[0]; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 12 } }
                    Repeater {
                        model: panel.rights
                        Check { required property var modelData; readonly property int bit: modelData[1] << who.modelData[1]; width: (column.width - 58) / 3; look: panel.look; Accessible.name: who.modelData[0] + ": " + modelData[0]; on: (panel.details.mode & bit) !== 0; enabled: panel.entry.writable !== false; onToggled: on => panel.space.vault.jobs.start("allow", [panel.path], "", [], { mode: on ? panel.details.mode | bit : panel.details.mode & ~bit }) }
                    }
                }
            }
            Title { visible: panel.entry.folder === false; text: "Checksum" }
            Row {
                visible: panel.entry.folder === false
                spacing: 6
                Repeater { model: ["MD5", "SHA-1", "SHA-256"]; GlassButton { required property string modelData; height: 26; look: panel.look; text: modelData; enabled: !(panel.details.sums || {})[modelData]; onClicked: panel.details.add(modelData) } }
            }
            Repeater { model: Object.keys(panel.details.sums || {}); Fact { required property string modelData; width: column.width; look: panel.look; label: modelData; value: panel.details.sums[modelData] || "" } }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
