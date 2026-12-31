import QtQuick
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// The logo as a thing with a weight: it falls into its place and comes to rest, or fills up like a glass (`full`, 0..1).
Item {
    id: logo
    required property var look
    property real full: 1
    property bool still: false            // it does not fall, it is there
    readonly property string file: Qt.resolvedUrl(look.dark ? "../../shell/look/logo.svg" : "../../shell/look/logo-dark.svg")
    property real time: 0
    readonly property real thrown: Newton.jumpTo(height * 1.8)
    readonly property var now: Newton.bounceAt(thrown, Newton.world.restitution * Math.min(1, Newton.world.amount), time + thrown / Newton.g())   // from the top of a throw
    readonly property bool resting: still || Newton.world.amount <= 0 || now.done
    FrameAnimation { running: logo.visible && !logo.resting; onTriggered: logo.time += Math.min(frameTime, 0.05) }

    Body { id: level; size: 200; material: Newton.GEL; fine: 0.0005; goal: logo.full }
    Item {
        width: logo.width
        height: logo.height
        y: logo.resting ? 0 : -logo.now.y
        Image { anchors.fill: parent; source: logo.file; sourceSize: Qt.size(width * 2, height * 2); opacity: logo.full < 1 ? 0.16 : 0 }
        Item {
            anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
            // The drawing leaves 6.5 % free at each end.
            height: logo.full >= 1 && !level.moving ? parent.height : parent.height * (0.065 + 0.87 * Math.max(0, Math.min(1, level.value)))
            clip: true
            Image { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: logo.height; source: logo.file; sourceSize: Qt.size(width * 2, height * 2) }
        }
    }
}
