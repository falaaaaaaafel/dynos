pragma ComponentBehavior: Bound
import QtQuick

// A few colours to choose from.
Row {
    id: swatches
    required property var look
    property string chosen: ""
    property var colours: [["#ffffff", "White"], ["#ffe45c", "Yellow"], ["#8fe388", "Green"], ["#7cc7ff", "Blue"], ["#ff9f8a", "Coral"], ["#1d1d1f", "Black"]]
    signal picked(string colour)
    spacing: 8
    Repeater {
        model: swatches.colours
        Rectangle {
            id: one
            required property var modelData
            width: 18
            height: 18
            radius: 9
            color: modelData[0]
            border { width: 1; color: Qt.rgba(0.5, 0.5, 0.5, 0.6) }
            activeFocusOnTab: true
            Accessible.role: Accessible.RadioButton
            Accessible.name: modelData[1]
            Keys.onSpacePressed: swatches.picked(modelData[0])
            Rectangle { anchors { fill: parent; margins: -3 } radius: width / 2; color: "transparent"; visible: one.activeFocus || swatches.chosen.toLowerCase() === one.modelData[0]; border { width: 2; color: swatches.look.accent } }
            TapHandler { onTapped: swatches.picked(one.modelData[0]) }
        }
    }
}
