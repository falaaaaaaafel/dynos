pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Everything the file tells about itself, and what of it one can take away.
Item {
    id: panel
    required property var look
    required property var space
    readonly property var folio: space.folio
    readonly property double leaf: folio ? folio.currentLeaf : 0
    property var told: ({ facts: [] })
    property double of: 0
    readonly property var groups: { const all = []; for (const f of told.facts || []) { let g = all.find(x => x.name === f.group); if (!g) all.push(g = { name: f.group, rows: [] }); g.rows.push(f) } return all }
    function look_() { if (folio) folio.inspect(leaf) }
    onLeafChanged: soon.restart()
    Timer { id: soon; interval: 90; running: true; onTriggered: panel.look_() }
    Connections { target: panel.folio; function onInspected(leaf, facts) { if (leaf === panel.leaf) { panel.told = facts; panel.of = leaf } } function onChanged() { soon.restart() } }

    Flickable {
        id: view
        anchors { fill: parent; leftMargin: 1 }
        topMargin: panel.space.frame.barHeight
        contentHeight: column.height + 2 * Corner.PAD
        clip: true
        Column {
            id: column
            x: Corner.PAD
            y: Corner.PAD
            width: view.width - 2 * Corner.PAD
            spacing: 7
            Repeater {
                model: panel.groups
                Column {
                    id: group
                    required property var modelData
                    width: column.width
                    spacing: 6
                    bottomPadding: 8
                    Text { textFormat: Text.PlainText; text: group.modelData.name; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; weight: Font.DemiBold } }
                    Repeater { model: group.modelData.rows; Fact { required property var modelData; width: group.width; look: panel.look; label: modelData.name; value: modelData.value } }
                }
            }
            GlassButton { visible: panel.told.placed === true; look: panel.space.plain; text: "Remove Location Info"; onClicked: panel.space.run("forget:1") }
            GlassButton { visible: panel.told.told === true && !panel.space.pdf; look: panel.space.plain; text: "Remove Camera Info"; onClicked: panel.space.run("forget:2") }
            GlassButton { visible: panel.space.pdf && panel.space.now.change; look: panel.space.plain; text: "Document Properties…"; onClicked: panel.space.run("details") }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
