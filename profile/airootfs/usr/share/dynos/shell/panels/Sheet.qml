import QtQuick
import Quickshell
import Quickshell.Wayland
import "../kit"
import "../look"
import "../look/Corner.js" as Corner
import "../physics"
import "../physics/Newton.js" as Newton

// A question or a small window of the desktop itself, in the middle of the screen: it falls in, and a wrong key shakes it.
PanelWindow {
    id: sheet
    required property var desk
    property bool open: false
    property string name: "dynos-sheet"
    default property alias content: room.data
    property var buttons: []              // [{ text, accent, run, stays }]: `stays` leaves it open
    signal cancelled()

    function show() { open = true; fall.jump(-120); fall.goal = 0; room.forceActiveFocus() }
    function close() { open = false }
    function refuse() { jolt.kick(1400) } // no: it shakes its head

    screen: desk.screen
    visible: open
    implicitWidth: room.width + 120
    implicitHeight: room.height + row.height + 180
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: sheet.name
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    BackgroundEffect.blurRegion: GlassArea { pane: pane; there: sheet.open; follow: fall.value }

    Body { id: fall; size: 260; material: Newton.GEL }
    Body { id: jolt; size: 30; material: Newton.RUBBER }
    Item {
        id: board
        x: 60 + jolt.value
        y: 60 + fall.value * 0.5
        width: room.width
        height: room.height + (row.visible ? row.height + 20 : 0)
        Pane { id: pane; anchors.fill: parent; look: sheet.desk.look; radius: Corner.around(16, 8) }
        FocusScope {
            id: room
            width: childrenRect.width
            height: childrenRect.height
            focus: true
            Keys.onEscapePressed: { sheet.close(); sheet.cancelled() }
            Keys.onReturnPressed: { const b = sheet.buttons.find(one => one.accent); if (b) { if (!b.stays) sheet.close(); if (b.run) b.run() } }
        }
        Row {
            id: row
            anchors { right: parent.right; rightMargin: 20; bottom: parent.bottom; bottomMargin: 20 }
            visible: sheet.buttons.length > 0
            spacing: 10
            Repeater {
                model: sheet.buttons
                GlassButton { required property var modelData; look: sheet.desk.plain; text: modelData.text; accent: modelData.accent === true; onClicked: { if (!modelData.stays) sheet.close(); if (modelData.run) modelData.run() } }
            }
        }
    }
}
