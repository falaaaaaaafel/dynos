import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// One of many: its name, and what is chosen now; a click opens the menu with the others.
Item {
    id: choice
    required property var look
    property string label: ""
    property string shown: ""
    property real lead: 78
    signal opened(real x, real y)

    implicitWidth: 240
    implicitHeight: 28
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.ComboBox
    Accessible.name: label
    function show() { const p = box.mapToItem(null, 0, box.height + 4); opened(p.x, p.y) }
    Keys.onSpacePressed: show()
    Text { width: choice.lead - 8; visible: choice.label !== ""; anchors.verticalCenter: parent.verticalCenter; textFormat: Text.PlainText; text: choice.label; elide: Text.ElideRight; color: choice.look.text; font { family: choice.look.font; pixelSize: 12 } }
    Rectangle {
        id: box
        anchors { left: parent.left; leftMargin: choice.label ? choice.lead : 0; right: parent.right; verticalCenter: parent.verticalCenter }
        height: 26
        radius: Corner.free(height)
        color: over.hovered ? Qt.tint(choice.look.hover, choice.look.hover) : choice.look.hover
        border { width: choice.activeFocus ? 2 : 0; color: choice.look.accent }
        Text { anchors { left: parent.left; leftMargin: 10; right: arrows.left; rightMargin: 4; verticalCenter: parent.verticalCenter } textFormat: Text.PlainText; text: choice.shown; elide: Text.ElideRight; color: choice.look.text; font { family: choice.look.font; pixelSize: 12 } }
        Glyph { id: arrows; anchors { right: parent.right; rightMargin: 7; verticalCenter: parent.verticalCenter } name: "chevrons-up-down"; size: 13; color: choice.look.quiet }
        HoverHandler { id: over }
        TapHandler { onTapped: choice.show() }
    }
}
