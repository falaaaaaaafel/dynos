import QtQuick
import "../../shell/kit"
import "../../shell/look"

// One of many: a button with what is chosen; a menu below it has the rest.
GlassButton {
    id: choice
    required property var space
    property var items: []                // [{ id, label }]
    property string chosen: ""
    signal picked(string id)
    readonly property var now: items.find(i => i.id === chosen)
    implicitWidth: 170
    Text { anchors { left: parent.left; leftMargin: 14; right: arrow.left; rightMargin: 4; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; textFormat: Text.PlainText; text: choice.now ? choice.now.label : ""; color: choice.look.text; font { family: choice.look.font; pixelSize: 13 } }
    Glyph { id: arrow; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } name: "chevrons-up-down"; size: 13; color: choice.look.quiet }
    Accessible.name: hint + ": " + (now ? now.label : "")
    onClicked: { const p = mapToItem(null, 0, height + 6); space.popup(items.map(i => ({ id: i.id, label: i.label, checked: i.id === chosen })), p.x, p.y, id => choice.picked(id)) }
}
