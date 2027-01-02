import QtQuick
import "../../shell/look/Corner.js" as Corner
import "Typing.js" as Typing

// A line to type in, with its name before it if it has one.
Item {
    id: field
    required property var look
    property string label: ""
    property real lead: label ? 90 : 0    // where the box begins, the same for those below each other
    property alias text: input.text
    property alias input: input
    property bool secret: false
    signal submitted()

    implicitWidth: 260
    implicitHeight: 28
    Text { width: field.lead - 10; horizontalAlignment: Text.AlignRight; anchors.verticalCenter: parent.verticalCenter; textFormat: Text.PlainText; text: field.label; elide: Text.ElideRight; color: field.look.text; font { family: field.look.font; pixelSize: 13 } }
    Rectangle {
        anchors { fill: parent; leftMargin: field.lead }
        radius: Corner.free(height)
        color: field.look.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(1, 1, 1, 0.7)
        border { width: input.activeFocus ? 2 : 1; color: input.activeFocus ? field.look.accent : field.look.line }
        TextInput {
            id: input
            anchors { fill: parent; leftMargin: 9; rightMargin: 9 }
            verticalAlignment: TextInput.AlignVCenter
            clip: true
            selectByMouse: true
            activeFocusOnTab: true
            echoMode: field.secret ? TextInput.Password : TextInput.Normal
            color: field.look.text
            selectionColor: field.look.accent
            selectedTextColor: "#ffffff"
            font { family: field.look.font; pixelSize: 13 }
            onAccepted: field.submitted()
            Component.onCompleted: Typing.listen(input, input.Keys)
        }
    }
}
