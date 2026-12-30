import QtQuick
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// On or off. The knob is a drop: on its way it is drawn out.
Item {
    id: toggle
    required property var look
    property bool on: false
    signal clicked()
    implicitWidth: 40
    implicitHeight: 24
    activeFocusOnTab: true
    Accessible.role: Accessible.CheckBox
    Accessible.checked: on
    Keys.onSpacePressed: clicked()
    Rectangle { anchors.fill: parent; radius: height / 2; color: toggle.on ? toggle.look.accent : toggle.look.hover; Behavior on color { ColorAnimation { duration: 120 } } }
    Rectangle { anchors { fill: parent; margins: -2 } radius: height / 2; color: "transparent"; visible: toggle.activeFocus; border { width: 2; color: toggle.look.accent } opacity: 0.5 }
    Body { id: knob; size: 24; material: Newton.GLASS; fine: 0.02; goal: toggle.on ? 1 : 0 }
    Rectangle {
        readonly property var shape: Newton.squash(Math.min(0.3, Math.abs(knob.speed) * 0.02))
        width: 20 * shape.tall
        height: 20 * shape.wide
        radius: height / 2
        x: 12 + 16 * knob.value - width / 2
        anchors.verticalCenter: parent.verticalCenter
        color: "#ffffff"
    }
    TapHandler { onTapped: toggle.clicked() }
}
