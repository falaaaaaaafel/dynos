import QtQuick

// A colour as a round spot; a line through it means none.
Item {
    id: swatch
    required property var look
    property color colour: "transparent"
    property bool ring: false             // of a line, not of an area
    property real size: 18
    width: size
    height: size
    Rectangle {
        anchors.fill: parent
        radius: width / 2
        color: swatch.ring ? "transparent" : swatch.colour.a > 0 ? swatch.colour : swatch.look.dark ? "#2c2c2f" : "#ffffff"
        border { width: swatch.ring ? 4 : 1; color: swatch.ring ? swatch.colour : swatch.look.dark ? Qt.rgba(1, 1, 1, 0.3) : Qt.rgba(0, 0, 0, 0.2) }
        Rectangle { visible: swatch.colour.a === 0; anchors.centerIn: parent; width: 1.5; height: parent.height - 2; rotation: 45; color: "#e5332a" }
    }
}
