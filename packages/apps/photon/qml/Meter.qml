pragma ComponentBehavior: Bound
import QtQuick

// How loud it is, in dBFS: the light bar is the RMS, the line the peak of the last two seconds. 0 dBFS is all there is: what
// goes over it breaks, and the lamp says so.
Item {
    id: meter
    required property var look
    required property var recorder
    property bool numbers: true
    implicitHeight: numbers ? 26 : 8
    readonly property real floor: -60
    function part(db) { return Math.max(0, Math.min(1, (db - floor) / -floor)) }
    Accessible.role: Accessible.ProgressBar
    Accessible.name: "Level"
    Rectangle { id: rail; width: parent.width - 14; height: 8; radius: 4; color: meter.look.dark ? Qt.rgba(1, 1, 1, 0.15) : Qt.rgba(0, 0, 0, 0.1)
        Rectangle { height: parent.height; radius: 4; width: parent.width * meter.part(meter.recorder.rms); color: meter.recorder.rms > -9 ? "#ffcc00" : "#34c759" }
        Rectangle { visible: meter.recorder.hold > meter.floor; x: Math.min(parent.width - 3, parent.width * meter.part(meter.recorder.hold)); width: 3; height: parent.height; radius: 1.5; color: meter.recorder.hold > -3 ? meter.look.red : meter.look.text }
    }
    Rectangle { anchors.right: parent.right; width: 8; height: 8; radius: 4; color: meter.recorder.clipped ? meter.look.red : meter.look.hover }
    Repeater {
        model: meter.numbers ? [-60, -40, -20, -12, -6, 0] : []
        Text { required property int modelData; x: Math.max(0, Math.min(rail.width - width, rail.width * meter.part(modelData) - width / 2)); y: 12; text: String(modelData).replace("-", "−"); color: meter.look.quiet; font { family: meter.look.font; pixelSize: 9; features: ({ tnum: 1 }) } }
    }
}
