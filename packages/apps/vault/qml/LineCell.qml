import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// One file in a list: a small picture, its name, and what the columns ask for. Folders unfold in their place.
Item {
    id: cell
    property var look
    property var entry: ({})
    property bool odd: false
    property bool striped: true
    property bool picked: false
    property bool active: true
    property bool receiving: false
    property bool renaming: false
    property bool pale: false
    property real size: 18
    property string home: ""
    property var columns: []              // [{ id, width }] after the name
    property bool unfolds: true
    property bool leads: false            // a folder that opens to the right
    signal named(string name)

    readonly property color ink: picked && active ? "#ffffff" : look ? look.text : "black"
    readonly property color faint: picked && active ? Qt.rgba(1, 1, 1, 0.85) : look ? look.quiet : "grey"
    readonly property real indent: (entry.depth || 0) * 16 + (unfolds ? 24 : Corner.PAD - Corner.PLATE)
    readonly property real others: columns.reduce((a, c) => a + c.width, 0)

    function zone(x, y) {
        if (unfolds && entry.folder && x >= indent - 18 && x < indent) return "fold"
        return x < indent ? "" : x < name.x ? "icon" : x < name.x + name.width ? "name" : ""
    }
    function receive(momentum) { squash.kick(-momentum) }
    Body { id: squash; size: 30; material: Newton.RUBBER; fine: 0.001 }

    Rectangle {
        anchors.fill: parent
        radius: Corner.free(height)
        color: cell.picked ? (cell.active ? cell.look.accent : cell.look.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.12))
             : cell.odd && cell.striped ? (cell.look.dark ? Qt.rgba(1, 1, 1, 0.035) : Qt.rgba(0, 0, 0, 0.032)) : "transparent"
        border { width: cell.receiving ? 2 : 0; color: cell.look.accent }
    }
    Glyph {
        visible: cell.unfolds && cell.entry.folder === true
        x: cell.indent - 16
        anchors.verticalCenter: parent.verticalCenter
        name: "chevron-right"
        size: 13
        line: 2.6
        color: cell.faint
        rotation: cell.entry.open ? 90 : 0
        Behavior on rotation { SpringAnimation { spring: 6; damping: 0.5; epsilon: 0.5 } }
    }
    FileIcon {
        id: picture
        x: cell.indent
        anchors.verticalCenter: parent.verticalCenter
        entry: cell.entry.path ? cell.entry : null
        size: cell.size
        look: cell.look
        home: cell.home
        pale: cell.pale
        readonly property var form: Newton.squash(squash.value)
        transform: Scale { origin.x: cell.size / 2; origin.y: cell.size; xScale: picture.form.wide; yScale: picture.form.tall }
    }
    NameLabel {
        id: name
        x: cell.indent + cell.size + 6
        anchors.verticalCenter: parent.verticalCenter
        look: cell.look
        line: true
        text: cell.entry.name || ""
        tags: cell.entry.dots || []
        room: Math.max(20, cell.width - x - cell.others - (cell.leads ? 20 : 0))
        picked: cell.picked
        active: cell.active
        renaming: cell.renaming
        whole: cell.entry.folder === true
        onNamed: n => cell.named(n)
    }
    Glyph { visible: cell.leads && cell.entry.folder === true; anchors { right: parent.right; rightMargin: Corner.PAD - Corner.PLATE; verticalCenter: parent.verticalCenter } name: "chevron-right"; size: 12; line: 2.4; color: cell.faint }
    Row {
        anchors { right: parent.right; verticalCenter: parent.verticalCenter }
        Repeater {
            model: cell.columns.length
            Text {
                required property int index
                readonly property var column: cell.columns[index] || { id: "", width: 0 }
                width: column.width
                leftPadding: 8
                rightPadding: 8
                horizontalAlignment: column.id === "size" ? Text.AlignRight : Text.AlignLeft
                textFormat: Text.PlainText
                text: column.id === "tags" ? (cell.entry.tags || []).join(", ") : cell.entry[{ size: "sizeText", modified: "dateText", created: "createdText", kind: "kindText", where: "where" }[column.id]] || ""
                elide: Text.ElideRight
                color: cell.faint
                font { family: cell.look ? cell.look.font : ""; pixelSize: 12; features: ({ tnum: 1 }) }
            }
        }
    }
}
