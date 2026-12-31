import QtQuick
import "../../shell/kit"
import "../../shell/look"

// A pane of glass over the window that has the keyboard until it is gone. It comes out of the pointer, or out of its middle.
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
    readonly property bool there: plate.there
    default property alias content: plane.data
    signal cancelled()

    anchors.fill: parent
    visible: there
    function shut() { open = false; room.focusPane() }

    onOpenChanged: if (open) hand.bear(plate)
    Press { id: hand; parent: sheet.parent }
    Rectangle { anchors.fill: parent; color: "#000000"; opacity: sheet.dim * plate.morph.value }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; hoverEnabled: true; onPressed: sheet.cancelled(); onWheel: e => e.accepted = true }
    MorphPane {
        id: plate
        look: sheet.look
        open: sheet.open
        clear: 0
        width: Math.min(sheet.wide, sheet.room.width - 24)
        height: Math.min(sheet.tall, sheet.room.height - 24)
        x: Math.round((parent.width - width) / 2)
        y: Math.round(Math.max(12, sheet.away))
        MouseArea { anchors.fill: parent }
        Item { id: plane; anchors.fill: parent; anchors.margins: sheet.edge }
    }
}
