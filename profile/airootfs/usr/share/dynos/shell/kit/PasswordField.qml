import QtQuick
import "../look"

// The capsule for a password: as SearchField, and nothing of what is typed can be read, copied or remembered.
Item {
    id: field
    required property var look
    property string hint: "Password"
    property bool shown: false            // a code that may be read, not a password
    property bool touch: false            // a finger on Touch ID does it too
    readonly property bool filled: input.text !== ""
    readonly property alias input: input
    signal submitted()

    // What was typed, once: it is in the field no more.
    function take() { const words = input.text; input.clear(); return words }

    implicitWidth: 200
    implicitHeight: 32
    opacity: enabled ? 1 : 0.5

    Pane { anchors.fill: parent; look: field.look; radius: height / 2; shadow: 0; contrast: 4.5 }
    Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; visible: input.activeFocus; border { width: 2; color: field.look.accent } }
    Glyph { id: lock; x: 10; anchors.verticalCenter: parent.verticalCenter; name: "lock"; size: 15; color: field.look.quiet }
    TextInput {
        id: input
        anchors { left: lock.right; leftMargin: 7; right: finger.left; rightMargin: finger.visible ? 7 : 2; verticalCenter: parent.verticalCenter }
        clip: true
        focus: true
        echoMode: field.shown ? TextInput.Normal : TextInput.Password
        passwordCharacter: "\u2022"
        inputMethodHints: Qt.ImhSensitiveData | Qt.ImhHiddenText | Qt.ImhNoPredictiveText | Qt.ImhNoAutoUppercase
        color: field.look.text
        selectionColor: field.look.accent
        selectedTextColor: "#ffffff"
        font { family: field.look.font; pixelSize: 13 }
        Accessible.role: Accessible.EditableText
        Accessible.name: field.hint
        Accessible.passwordEdit: !field.shown
        onAccepted: field.submitted()
        Text { visible: input.text === ""; textFormat: Text.PlainText; text: field.hint; color: field.look.quiet; font: input.font }
    }
    Glyph {
        id: finger
        anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
        name: "fingerprint"
        visible: field.touch
        size: visible ? 18 : 0
        line: 1.8
        color: field.look.accent
    }
}
