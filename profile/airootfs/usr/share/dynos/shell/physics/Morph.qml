import QtQuick
import "Morph.js" as Law
import "Newton.js" as Newton

// Opens a thing out of a circle and closes it into one (Morph.js). Lay the thing out as it is when it is open; give its Pane the
// `shape`, and what lies on it `opacity: ink` and `transform: morph.lay`.
QtObject {
    id: morph

    property bool open: false
    property real width: 0                // of the thing when it is open
    property real height: 0
    property real corner: 0
    property point from: Qt.point(width / 2, height / 2) // the middle of the circle, seen from its upper left corner
    property real size: Law.SEED          // of the circle

    readonly property bool there: open || way.value > 0.01
    readonly property bool moving: way.moving || birth.running
    readonly property real value: way.value
    readonly property var shape: Law.at(way.value, { width: width, height: height }, corner, { x: from.x, y: from.y, size: size })
    readonly property real ink: there ? Math.max(0.002, Law.ink(way.value)) : 0

    // The first picture is the circle, and not nothing. In that picture everything that lies on the thing is drawn too, too faint to be
    // seen (`ink`): the letters and icons are ready then, and the way is not held up in its middle. It sets off when that picture is out.
    onOpenChanged: {
        birth.stop()
        if (!open) way.goal = 0
        else if (way.value < Law.BORN) { way.jump(Law.BORN); birth.start() }
        else way.goal = 1
    }
    function drop() { birth.stop(); way.jump(0) } // gone at once
    property FrameAnimation birth: FrameAnimation {
        property int seen: 0
        onRunningChanged: seen = 0
        onTriggered: if (++seen > 2) { stop(); way.goal = 1 }
    }

    // It opens so that the eye can follow, and is out of the way sooner. A large thing takes longer, but nobody waits for it.
    property Body way: Body { id: way; size: Math.max(160, Math.min(420, Math.max(morph.width, morph.height))); material: morph.open ? Newton.GEL : Newton.STEEL; fine: 0.0004 }

    readonly property Matrix4x4 lay: Matrix4x4 {
        readonly property real part: Law.part(morph.shape, morph)
        matrix: Qt.matrix4x4(part, 0, 0, morph.shape.x + (morph.shape.width - part * morph.width) / 2, 0, part, 0, morph.shape.y + (morph.shape.height - part * morph.height) / 2, 0, 0, 1, 0, 0, 0, 0, 1)
    }
}
