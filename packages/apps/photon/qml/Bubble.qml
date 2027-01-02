import QtQuick
import QtQuick.Window
import Dynos.Photon 1.0

// The picture of the camera as a disc that stays above all windows. It is moved by dragging, and its wheel makes it larger.
Window {
    id: bubble
    required property var look
    readonly property var eye: photon.eye
    property int side: 200
    width: side
    height: side
    visible: true
    color: "transparent"
    title: "Camera – Photon"
    flags: Qt.Window | Qt.FramelessWindowHint
    Rectangle { anchors.fill: parent; radius: width / 2; color: "#1c1c1e" }
    CameraView { anchors { fill: parent; margins: 1.5 } round: true; recorder: bubble.eye }
    Rectangle { anchors.fill: parent; radius: width / 2; color: "transparent"; border { width: 3; color: "#ffffff" } }
    Text { visible: bubble.eye.trouble !== ""; anchors.centerIn: parent; width: parent.width - 50; wrapMode: Text.Wrap; horizontalAlignment: Text.AlignHCenter; textFormat: Text.PlainText; text: bubble.eye.trouble; color: "#ffffff"; font { family: bubble.look.font; pixelSize: 11 } }
    DragHandler { target: null; onActiveChanged: if (active) bubble.startSystemMove() }
    WheelHandler { onWheel: e => { const to = Math.max(120, Math.min(400, bubble.side + (e.angleDelta.y > 0 ? 20 : -20))); if (to !== bubble.side) { bubble.side = to; photon.desktop.resize(bubble, to, to) } } }
    Component.onCompleted: { eye.peek(); photon.desktop.pin(bubble, true); photon.desktop.place(bubble, Screen.virtualX + Screen.width - side - 28, Screen.virtualY + Screen.height - side - 28) }
    Component.onDestruction: eye.close()
}
