import QtQuick
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// One file among icons: its picture, and below it its name in at most two lines.
Item {
    id: cell
    property var look
    property var entry: ({})
    property bool odd: false
    property bool picked: false
    property bool active: true
    property bool receiving: false        // something is held over this folder
    property bool renaming: false
    property bool pale: false
    property real size: 64
    property string home: ""
    signal named(string name)

    function zone(x, y) {
        const within = i => x >= i.x && x <= i.x + i.width && y >= i.y && y <= i.y + i.height
        return within(plate) ? "icon" : within(label) ? "name" : ""
    }
    function receive(momentum) { squash.kick(-momentum) }
    Body { id: squash; size: cell.size; material: Newton.RUBBER; fine: 0.001 }

    Rectangle {
        id: plate
        anchors.horizontalCenter: parent.horizontalCenter
        width: cell.size + 14
        height: cell.size + 12
        radius: Corner.free(height)
        color: cell.picked || cell.receiving ? (cell.look.dark ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0, 0, 0, 0.09)) : "transparent"
        border { width: cell.receiving ? 2 : 0; color: cell.look.accent }
    }
    FileIcon {
        id: picture
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 6 }
        entry: cell.entry.path ? cell.entry : null
        size: cell.size
        dark: cell.look ? cell.look.dark : false
        home: cell.home
        pale: cell.pale
        readonly property var form: Newton.squash(squash.value)
        transform: Scale { origin.x: cell.size / 2; origin.y: cell.size; xScale: picture.form.wide; yScale: picture.form.tall }
    }
    NameLabel {
        id: label
        anchors { horizontalCenter: parent.horizontalCenter; top: plate.bottom; topMargin: 3 }
        look: cell.look
        text: cell.entry.name || ""
        tags: cell.entry.dots || []
        room: cell.width - 8
        picked: cell.picked
        active: cell.active
        renaming: cell.renaming
        whole: cell.entry.folder === true
        onNamed: name => cell.named(name)
    }
}
