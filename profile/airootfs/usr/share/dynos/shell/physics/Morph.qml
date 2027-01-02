import QtQuick
import "Beat.js" as Beats
import "Morph.js" as Law
import "Newton.js" as Newton

// Opens a thing out of a point and closes it into that (Morph.js). Lay the thing out as it is when it is open; give its Pane the
// `shape` and `opacity: glass`, and what lies on it `opacity: ink` and `transform: morph.lay`.
QtObject {
    id: morph

    property bool open: false
    property bool still: false            // it is there and gone at once: somebody else moves it
    property real width: 0                // of the thing when it is open
    property real height: 0
    property real corner: 0
    property point from: Qt.point(width / 2, height / 2) // the middle of the circle, seen from its upper left corner
    property real size: Law.SEED          // of the circle

    readonly property bool there: open || way.value > 0.01
    readonly property bool moving: way.moving || birth.running
    readonly property real value: way.value
    readonly property var shape: Law.at(way.value, { width: width, height: height }, corner, { x: from.x, y: from.y, size: size })
    readonly property real glass: there ? Law.glass(way.value) : 0
    readonly property bool near: open && way.value > 0.6 // what is on it lies almost where it will be, and can be pressed
    readonly property real ink: there ? Math.max(0.002, Law.ink(way.value)) : 0

    // In the first picture all of it is there, but faint: the letters and icons are ready then, and the way is not held up in its middle. The
    // next one is the first step of the way already: as soon as a window drew (Beat.js), or after three ticks where no window says so.
    onOpenChanged: {
        birth.stop()
        if (still) way.jump(open ? 1 : 0)
        else if (!open) way.goal = 0
        else if (way.value < Law.BORN) { way.jump(Law.BORN); birth.start() }
        else way.goal = 1
    }
    function drop() { birth.stop(); way.jump(0) } // gone at once
    property FrameAnimation birth: FrameAnimation {
        property int seen: 0
        property int since: 0
        onRunningChanged: { seen = 0; since = Beats.shows() }
        onTriggered: if (++seen > 2 || Beats.shows() !== since) { stop(); way.goal = 1; way.step(Beats.one()) }
    }

    // It closes as it opened, by the same spring: one that is faster takes a large thing away in two pictures, and that is a leap and no way
    // back. A large thing takes longer, but nobody waits for it.
    property Body way: Body { id: way; size: Math.max(160, Math.min(420, Math.max(morph.width, morph.height))); material: Newton.GEL; fine: 0.0004 }

    readonly property Matrix4x4 lay: Matrix4x4 {
        readonly property real part: Law.part(morph.shape, morph, morph.corner)
        matrix: Qt.matrix4x4(part, 0, 0, morph.shape.x + (morph.shape.width - part * morph.width) / 2, 0, part, 0, morph.shape.y + (morph.shape.height - part * morph.height) / 2, 0, 0, 1, 0, 0, 0, 0, 1)
    }
}
