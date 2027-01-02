import QtQuick

// A value between two ends, set by dragging or with the arrow keys.
Item {
    id: slide
    required property var look
    property real from: 0
    property real to: 1
    property real value: 0
    property real step: (to - from) / 20
    property string name: ""
    property color shade: look.accent     // of the part before the knob
    signal moved(real value)

    implicitWidth: 120
    implicitHeight: 20
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: name
    readonly property real share: Math.max(0, Math.min(1, (value - from) / (to - from)))
    function put(x) { moved(from + (to - from) * Math.max(0, Math.min(1, (x - 7) / (width - 14)))) }
    Keys.onRightPressed: moved(Math.min(to, value + step))
    Keys.onLeftPressed: moved(Math.max(from, value - step))
    Rectangle { y: 8; width: parent.width; height: 4; radius: 2; color: slide.look.dark ? Qt.rgba(1, 1, 1, 0.18) : Qt.rgba(0, 0, 0, 0.13) }
    Rectangle { y: 8; width: knob.x + 7; height: 4; radius: 2; color: slide.shade }
    Rectangle { id: knob; x: slide.share * (slide.width - width); y: 3; width: 14; height: 14; radius: 7; color: "#ffffff"; border { width: slide.activeFocus ? 2 : 1; color: slide.activeFocus ? slide.look.accent : Qt.rgba(0, 0, 0, 0.22) } }
    MouseArea { anchors.fill: parent; preventStealing: true; onPressed: m => slide.put(m.x); onPositionChanged: m => slide.put(m.x) }
}
