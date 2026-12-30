import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// A pane of glass over the window that has the keyboard until it is gone.
Item {
    id: sheet
    required property var room
    required property var look
    property bool open: false
    property real wide: 380
    property real tall: 200
    readonly property real edge: 22       // beyond the rim, in which the glass bends what is behind it
    property real dim: 0                  // how much darker the window gets behind it
    // What lies on this glass is not of glass itself: one would see the window twice.
    readonly property Look inner: Look { dark: sheet.look.dark; accent: sheet.look.accent; solid: true }
    property real away: (room.height - height) / 2 // from the upper edge
    readonly property bool there: grow.value > 0.02
    default property alias content: plane.data
    signal cancelled()

    anchors.fill: parent
    visible: there
    function shut() { open = false; room.focusPane() }

    Body { id: grow; size: 160; material: sheet.open ? Newton.GEL : Newton.STEEL; fine: 0.004; goal: sheet.open ? 1 : 0 }
    Rectangle { anchors.fill: parent; color: "#000000"; opacity: sheet.dim * Math.min(1, grow.value) }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; hoverEnabled: true; onPressed: sheet.cancelled(); onWheel: e => e.accepted = true }
    Item {
        id: plate
        width: Math.min(sheet.wide, sheet.room.width - 24)
        height: Math.min(sheet.tall, sheet.room.height - 24)
        x: Math.round((parent.width - width) / 2)
        y: Math.round(Math.max(12, sheet.away))
        opacity: Math.min(1, grow.value * 1.5)
        transform: Scale { origin.x: plate.width / 2; origin.y: plate.height / 2; xScale: 0.94 + 0.06 * grow.value; yScale: xScale }
        Pane { anchors.fill: parent; look: sheet.look; clear: 0; radius: Corner.free(Math.min(width, height)) }
        MouseArea { anchors.fill: parent }
        Item { id: plane; anchors.fill: parent; anchors.margins: sheet.edge }
    }
}
