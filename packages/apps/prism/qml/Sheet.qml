pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// Something the user has to answer before the window goes on: it comes down in front of it, and Escape sends it away.
FocusScope {
    id: sheet
    required property var look
    property bool open: false
    property string title: ""
    property string text: ""
    property real wide: 420
    property var buttons: []              // [{ id, label, accent, danger, off }], the last one is the usual
    property alias extra: extra.data      // left of the buttons
    default property alias content: body.data
    readonly property bool there: fall.value > 0.01
    readonly property Look inner: Look { dark: sheet.look.dark; accent: sheet.look.accent; solid: true } // what lies on glass is not of glass itself
    signal pressed(string id)
    signal cancelled()

    anchors.fill: parent
    visible: there
    onOpenChanged: if (open) forceActiveFocus()
    function submit() { const usual = buttons[buttons.length - 1]; if (usual && !usual.off) pressed(usual.id) }
    Keys.onEscapePressed: cancelled()
    Keys.onReturnPressed: submit()
    Keys.onEnterPressed: submit()

    Body { id: fall; size: 160; material: sheet.open ? Newton.GLASS : Newton.STEEL; fine: 0.001; goal: sheet.open ? 1 : 0 }
    Rectangle { anchors.fill: parent; color: "#000000"; opacity: 0.22 * Math.min(1, fall.value) }
    MouseArea { anchors.fill: parent; enabled: sheet.open; acceptedButtons: Qt.AllButtons; onWheel: w => w.accepted = true } // nothing below is touched
    Item {
        id: card
        anchors.horizontalCenter: parent.horizontalCenter
        width: Math.min(sheet.wide, sheet.width - 24)
        height: Math.min(column.implicitHeight + 36, sheet.height - 24)
        y: (sheet.height - height) / 2 - (1 - fall.value) * 60
        opacity: Math.min(1, fall.value * 1.6)
        Pane { id: pane; anchors.fill: parent; look: sheet.look; radius: Corner.free(Math.min(parent.width, parent.height)); clear: 0.4 } // there is much to read on it
        Column {
            id: column
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 18 }
            spacing: 14
            Text { width: parent.width; visible: text !== ""; text: sheet.title; wrapMode: Text.Wrap; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { width: parent.width; visible: text !== ""; text: sheet.text; wrapMode: Text.Wrap; maximumLineCount: 12; elide: Text.ElideRight; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 13 } }
            Item { id: body; width: parent.width; height: childrenRect.height; visible: height > 0 }
            Item {
                width: parent.width
                height: 32
                Row { id: extra; anchors.verticalCenter: parent.verticalCenter }
                Row {
                    anchors.right: parent.right
                    spacing: 8
                    Repeater {
                        model: sheet.buttons
                        GlassButton { required property var modelData; look: sheet.inner; text: modelData.label; accent: modelData.accent === true; enabled: !modelData.off; onClicked: sheet.pressed(modelData.id) }
                    }
                }
            }
        }
    }
}
