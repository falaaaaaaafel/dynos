import QtQuick
import "../vault" as V

// A value with its name and its number. Clicked twice it goes back to where it was at first.
Item {
    id: dial
    required property var look
    property string label: ""
    property string shown: ""             // the number, as it is read
    property real lead: 78
    property real first: 0
    property alias from: slide.from
    property alias to: slide.to
    property alias value: slide.value
    property alias step: slide.step
    signal moved(real value)
    signal begun()
    signal ended()

    implicitWidth: 240
    implicitHeight: 24
    opacity: enabled ? 1 : 0.4
    Text { width: dial.lead - 8; visible: dial.label !== ""; anchors.verticalCenter: parent.verticalCenter; text: dial.label; elide: Text.ElideRight; color: dial.look.text; font { family: dial.look.font; pixelSize: 12 } }
    V.Slide {
        id: slide
        anchors { left: parent.left; leftMargin: dial.label ? dial.lead : 0; right: number.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
        look: dial.look
        name: dial.label
        onMoved: v => dial.moved(Math.abs(v - dial.first) < (to - from) * 0.015 ? dial.first : v) // it holds a little where it is neutral
    }
    // Above the slider, so that it knows of a press before the value moves, and until the hand lets go: one pull is one step to undo.
    Item { anchors.fill: slide; PointHandler { onActiveChanged: if (active) dial.begun(); else dial.ended() } }
    TapHandler { gesturePolicy: TapHandler.DragThreshold; onDoubleTapped: dial.moved(dial.first) }
    Text { id: number; width: dial.shown ? 44 : 0; anchors { right: parent.right; verticalCenter: parent.verticalCenter } horizontalAlignment: Text.AlignRight; text: dial.shown; color: dial.look.quiet; font { family: dial.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
}
