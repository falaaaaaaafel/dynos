import QtQuick
import "../look"
import "../look/Corner.js" as Corner

// Buttons of a bar that belong together: one capsule of glass around them, GlassGroup { look: …; GlassButton { flat: true … } }. With `parted`
// a thin line stands between two of them, but not beside the one that is chosen: its own edge parts it from the others.
Item {
    id: group
    required property var look
    property bool parted: false
    default property alias buttons: row.data
    readonly property var all: row.visibleChildren.filter(b => b.flat !== undefined)

    implicitWidth: row.implicitWidth
    implicitHeight: look.bar === true ? Corner.CONTROL : 32
    Pane { visible: group.width > 0; anchors.fill: parent; look: group.look; radius: height / 2; shadow: 0; contrast: 4.5 }
    Row { id: row; height: parent.height }
    Repeater {
        model: group.parted ? Math.max(0, group.all.length - 1) : 0
        Rectangle {
            required property int index
            readonly property Item before: group.all[index] || null
            readonly property Item after: group.all[index + 1] || null
            visible: before !== null && after !== null && !before.on && !after.on
            x: after ? after.x - 0.5 : 0
            anchors.verticalCenter: parent.verticalCenter
            width: 1
            height: parent.height / 2
            color: group.look.line
        }
    }
}
