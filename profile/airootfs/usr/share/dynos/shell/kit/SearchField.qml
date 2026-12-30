import QtQuick
import "../look"

// The capsule to search in.
Item {
    id: field
    required property var look
    property alias text: input.text
    property string hint: "Search"
    property string glyph: "search"
    readonly property alias input: input
    signal submitted(string text)
    signal cancelled()

    implicitWidth: 200
    implicitHeight: 32

    Pane { anchors.fill: parent; look: field.look; radius: height / 2; smoothness: 0; shade: null; color: field.look.card }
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
        onAccepted: field.submitted(text)
        Keys.onEscapePressed: { text = ""; field.cancelled() }
        Text { visible: input.text === ""; text: field.hint; color: field.look.quiet; font: input.font }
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
