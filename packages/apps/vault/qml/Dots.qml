import QtQuick
import "../../shell/look"

// The colors a file can be marked with, to turn on and off.
Row {
    id: dots
    required property var look
    property var colors: []               // [{ name, colour }]
    property var on: []                   // the names of those it has
    signal turned(string name, bool on)
    spacing: 7
    Repeater {
        model: dots.colors
        Rectangle {
            id: dot
            required property var modelData
            readonly property bool has: dots.on.indexOf(modelData.name) >= 0
            width: 18
            height: 18
            radius: width / 2
            color: modelData.colour
            border { width: activeFocus ? 2 : 1; color: activeFocus ? dots.look.accent : dots.look.line }
            activeFocusOnTab: true
            Accessible.role: Accessible.CheckBox
            Accessible.name: modelData.name
            Accessible.checked: has
            Keys.onSpacePressed: dots.turned(modelData.name, !has)
            Glyph { visible: dot.has; anchors.centerIn: parent; name: "check"; size: 12; line: 3; color: "#ffffff" }
            TapHandler { onTapped: dots.turned(dot.modelData.name, !dot.has) }
        }
    }
}
