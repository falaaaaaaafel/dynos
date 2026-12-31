import QtQuick
import "../../shell/physics/Newton.js" as Newton

// What was on the page falls out of it. It is a picture only: the page below is empty and ready at once.
Item {
    id: fall
    required property var term
    readonly property real length: 0.38   // seconds
    signal ready()                        // the picture is taken

    function begin() { clock.stop(); time = 0; waiting = true; falling.item.source.scheduleUpdate() }
    function go() { if (waiting) { waiting = false; ready(); clock.start() } }
    property bool waiting: false
    property real time: 0
    Timer { interval: 100; running: fall.waiting; onTriggered: fall.go() } // the page is cleared with or without a picture
    Loader {                              // the picture is as large as the page (50 MB): it is gone when the fall is over
        id: falling
        anchors.fill: parent
        active: fall.waiting || clock.running
        sourceComponent: ShaderEffect {
            ShaderEffectSource { id: picture; sourceItem: fall.term; live: false; visible: false; onScheduledUpdateCompleted: fall.go() }
            opacity: 1 - Math.pow(time / fall.length, 2)
            readonly property real time: fall.time
            readonly property var source: picture
            readonly property real gravity: Newton.g()
            readonly property real row: fall.term.cell.height
            readonly property real above: fall.term.pad
            readonly property real count: fall.term.grid.height
            readonly property real wait: 0.12 / Math.max(1, count)
            readonly property real high: height
            fragmentShader: Qt.resolvedUrl("fall.frag.qsb")
        }
    }
    NumberAnimation { id: clock; target: fall; property: "time"; from: 0; to: fall.length; duration: fall.length * 1000 }
}
