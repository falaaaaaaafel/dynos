import QtQuick
import "../look"
import "../look/Corner.js" as Corner

// The capsule to search in.
Item {
    id: field
    required property var look
    property alias text: input.text
    property string hint: "Search"
    property string glyph: "search"
    property bool keeps: false            // Esc is only told: what was typed stays
    property Item before: null            // its keys are asked first, also for those that the text would take
    readonly property alias input: input
    signal submitted(string text)
    signal cancelled()

    implicitWidth: 200
    implicitHeight: look.bar === true ? Corner.CONTROL : 32

    Pane { anchors.fill: parent; look: field.look; radius: height / 2; shadow: 0; contrast: 4.5 }
    Rectangle { anchors.fill: parent; radius: height / 2; color: "transparent"; visible: input.activeFocus; border { width: 2; color: field.look.accent } }
    Glyph { id: lens; x: 10; anchors.verticalCenter: parent.verticalCenter; name: field.glyph; size: 15; color: field.look.quiet }
    TextInput {
        id: input
        anchors { left: lens.right; leftMargin: 7; right: wipe.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
        clip: true
        selectByMouse: true
        color: field.look.text
        selectionColor: field.look.accent
        selectedTextColor: "#ffffff"
        font { family: field.look.font; pixelSize: 13 }
        Keys.forwardTo: field.before ? [field.before] : []
        onAccepted: field.submitted(text)
        Keys.onEscapePressed: { if (!field.keeps) text = ""; field.cancelled() }
        Text { visible: input.text === ""; textFormat: Text.PlainText; text: field.hint; color: field.look.quiet; font: input.font }
    }
    Glyph {
        id: wipe
        anchors { right: parent.right; rightMargin: 9; verticalCenter: parent.verticalCenter }
        name: "circle-x"
        size: visible ? 15 : 0
        visible: input.text !== ""
        color: field.look.quiet
        TapHandler { onTapped: input.text = "" }
    }
}
