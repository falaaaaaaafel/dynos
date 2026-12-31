import QtQuick
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "../vault" as V

// The red key: round it begins, square it ends.
Item {
    id: key
    required property var look
    required property var recorder
    readonly property bool waits: recorder.state === "finishing" || recorder.state === "" // it is put together
    readonly property bool runs: recorder.state === "recording" || recorder.state === "paused"
    signal clicked()
    width: 44
    height: 44
    activeFocusOnTab: true
    enabled: !waits
    Accessible.role: Accessible.Button
    Accessible.name: runs ? "Stop Recording" : recorder.state === "counting" ? "Cancel" : "Record"
    Keys.onSpacePressed: clicked()
    Body { id: press; size: 40; material: Newton.RUBBER; fine: 0.002; goal: touch.pressed ? -0.1 : 0 }
    scale: 1 + press.value
    Rectangle { anchors.fill: parent; radius: width / 2; color: "transparent"; border { width: 3; color: key.activeFocus ? key.look.accent : key.look.text } }
    Rectangle {
        anchors.centerIn: parent
        visible: !key.waits
        width: key.runs || key.recorder.state === "counting" ? 17 : 34
        height: width
        radius: key.runs || key.recorder.state === "counting" ? 4 : 17
        color: key.look.red
        Behavior on width { NumberAnimation { duration: 140 } }
        Behavior on radius { NumberAnimation { duration: 140 } }
    }
    V.Ring { visible: key.waits; anchors.centerIn: parent; width: 22; height: 22; ink: key.look.text; share: -1 }
    TapHandler { id: touch; onTapped: key.clicked() }
}
