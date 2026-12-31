import QtQuick

// One band of the equaliser: an octave, louder or softer by up to 12 dB.
Item {
    id: band
    required property var look
    property string name: ""
    property real value: 0                // dB
    readonly property real most: 12
    signal moved(real value)

    implicitWidth: 24
    implicitHeight: 128
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: name + " Hz"
    function put(y) { const v = most * (1 - 2 * Math.max(0, Math.min(1, (y - 7) / (rail.height - 14)))); moved(Math.abs(v) < 0.7 ? 0 : Math.round(v * 2) / 2) }
    Keys.onUpPressed: moved(Math.min(most, value + 1))
    Keys.onDownPressed: moved(Math.max(-most, value - 1))
    Item {
        id: rail
        width: parent.width
        height: parent.height - 18
        readonly property real middle: height / 2
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 4; height: parent.height; radius: 2; color: band.look.dark ? Qt.rgba(1, 1, 1, 0.18) : Qt.rgba(0, 0, 0, 0.13) }
        Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 4; radius: 2; y: Math.min(rail.middle, knob.y + 7); height: Math.abs(knob.y + 7 - rail.middle); color: band.look.accent }
        Rectangle { id: knob; anchors.horizontalCenter: parent.horizontalCenter; y: (1 - band.value / band.most) / 2 * (rail.height - height); width: 14; height: 14; radius: 7; color: "#ffffff"; border { width: band.activeFocus ? 2 : 1; color: band.activeFocus ? band.look.accent : Qt.rgba(0, 0, 0, 0.22) } }
        MouseArea { anchors.fill: parent; preventStealing: true; onPressed: m => band.put(m.y); onPositionChanged: m => band.put(m.y); onDoubleClicked: band.moved(0) }
    }
    Text { anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } text: band.name; color: band.look.quiet; font { family: band.look.font; pixelSize: 9 } }
}
