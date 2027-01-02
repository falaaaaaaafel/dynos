import QtQuick
import "Marks.js" as Marks

// The marks of one app on the rim of the Dock: a dot for each window, longer ones when it is in front, in the accent color when it asks for
// attention.
Item {
    id: mark
    required property var one             // as in DockView.items
    required property var look
    property real base: 52
    property bool upright: false
    readonly property int many: Marks.marksOf(one, base)
    readonly property real each: Marks.lengthOf(one, base)
    readonly property real span: many * each + Math.max(0, many - 1) * Marks.GAP
    visible: many > 0
    width: upright ? Marks.DOT : span
    height: upright ? span : Marks.DOT
    Repeater {
        model: mark.many
        Rectangle {
            required property int index
            readonly property real along: index * (mark.each + Marks.GAP)
            x: mark.upright ? 0 : along
            y: mark.upright ? along : 0
            width: mark.upright ? Marks.DOT : mark.each
            height: mark.upright ? mark.each : Marks.DOT
            radius: Marks.DOT / 2
            color: mark.one.urgent ? mark.look.accent : Qt.alpha(mark.look.text, 0.75)
            Rectangle { z: -1; anchors { fill: parent; margins: -1 } radius: height / 2; color: mark.look.dark ? "black" : "white"; opacity: 0.4 } // glass without blur may have the same colour behind it
        }
    }
}
