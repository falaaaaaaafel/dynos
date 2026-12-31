pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import "../../shell/look/Corner.js" as Corner
import "Crop.js" as Crop

// The frame that says what is kept. It lies turned on the picture: what is inside it will be upright.
Item {
    id: box
    required property Item page
    required property var look
    required property var space
    readonly property var c: space.crop
    readonly property real k: page.k
    readonly property real wide: page.p ? page.p.w / k : 1 // of the picture, in its pixels
    readonly property real high: page.p ? page.p.h / k : 1
    readonly property var q: c ? Crop.corners(c).map(p => Qt.point(p.x * k, p.y * k)) : []
    visible: !!c && q.length === 4

    Shape {                               // the rest is dark
        anchors.fill: parent
        preferredRendererType: Shape.CurveRenderer
        ShapePath {
            fillColor: Qt.rgba(0, 0, 0, 0.5)
            strokeWidth: -1
            fillRule: ShapePath.OddEvenFill
            PathPolyline { path: [Qt.point(0, 0), Qt.point(box.width, 0), Qt.point(box.width, box.height), Qt.point(0, box.height), Qt.point(0, 0)] }
            PathPolyline { path: box.q.length ? box.q.concat([box.q[0]]) : [] }
        }
    }
    function between(a, b, t) { return Qt.point(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t) }
    // Thirds. With corners of its own the lines meet as they would on the sheet itself: by the cross ratio, not in equal steps.
    function across(t) {
        const [a, b, c_, d] = q
        if (!c.free) return [between(a, b, t), between(d, c_, t), between(a, d, t), between(b, c_, t)]
        const f = map(), at = (u, v) => { const w = f[6] * u + f[7] * v + 1; return Qt.point((f[0] * u + f[1] * v + f[2]) / w, (f[3] * u + f[4] * v + f[5]) / w) }
        return [at(t, 0), at(t, 1), at(0, t), at(1, t)]
    }
    function map() {                      // the unit square onto the four corners (Heckbert 1989)
        const [a, b, c_, d] = q, sx = a.x - b.x + c_.x - d.x, sy = a.y - b.y + c_.y - d.y, x1 = b.x - c_.x, x2 = d.x - c_.x, y1 = b.y - c_.y, y2 = d.y - c_.y, n = x1 * y2 - x2 * y1 || 1e-9
        const g = (sx * y2 - x2 * sy) / n, h = (x1 * sy - sx * y1) / n
        return [b.x - a.x + g * b.x, d.x - a.x + h * d.x, a.x, b.y - a.y + g * b.y, d.y - a.y + h * d.y, a.y, g, h]
    }
    Shape {
        anchors.fill: parent
        visible: box.q.length === 4
        preferredRendererType: Shape.CurveRenderer
        ShapePath { strokeColor: "#ffffff"; strokeWidth: 1.5; fillColor: "transparent"; PathPolyline { path: box.q.length ? box.q.concat([box.q[0]]) : [] } }
        ShapePath { strokeColor: Qt.rgba(1, 1, 1, 0.45); strokeWidth: 1; fillColor: "transparent"
            PathMultiline { paths: { if (box.q.length !== 4) return []; const one = box.across(1 / 3), two = box.across(2 / 3); return [[one[0], one[1]], [one[2], one[3]], [two[0], two[1]], [two[2], two[3]]] } }
        }
    }
    MouseArea {
        id: hand
        anchors { fill: parent; margins: -14 }
        property int grip: -2             // -2: nothing
        property var began: null
        property point from
        cursorShape: grip === -1 ? Qt.ClosedHandCursor : Qt.CrossCursor
        preventStealing: true
        function spots() { const q = box.q; return box.c.free ? q : [q[0], box.between(q[0], q[1], 0.5), q[1], box.between(q[1], q[2], 0.5), q[2], box.between(q[2], q[3], 0.5), q[3], box.between(q[3], q[0], 0.5)] }
        onPressed: m => {
            const x = m.x - 14, y = m.y - 14, near = spots().map((p, i) => [Math.hypot(p.x - x, p.y - y), i]).sort((a, b) => a[0] - b[0])[0]
            grip = near[0] < 18 ? near[1] : -1
            began = box.c
            from = Qt.point(x, y)
        }
        onPositionChanged: m => {
            if (grip < -1 || !began) return
            const dx = (m.x - 14 - from.x) / box.k, dy = (m.y - 14 - from.y) / box.k, a = -began.angle * Math.PI / 180, low = (v, most) => Math.max(0, Math.min(most, v))
            if (began.free) {
                const q = began.q.map((p, i) => grip < 0 || i === grip ? { x: low(p.x + dx, box.wide), y: low(p.y + dy, box.high) } : p)
                box.space.crop = Object.assign({}, began, { q: q })
            } else
                box.space.crop = Crop.pulled(began, grip, dx * Math.cos(a) - dy * Math.sin(a), dx * Math.sin(a) + dy * Math.cos(a), box.wide, box.high, m.modifiers & Qt.ShiftModifier)
        }
        onReleased: grip = -2
        onDoubleClicked: box.space.run("crop-do")
    }
    Repeater {
        model: box.visible ? hand.spots() : []
        Rectangle { required property var modelData; x: modelData.x - 6; y: modelData.y - 6; width: 12; height: 12; radius: 6; color: "#ffffff"; border { width: 1; color: Qt.rgba(0, 0, 0, 0.4) } }
    }
    Rectangle {
        visible: hand.grip > -2
        anchors.horizontalCenter: parent.horizontalCenter
        y: 12
        width: tells.implicitWidth + 14
        height: 22
        radius: Corner.free(height)
        color: Qt.rgba(0.1, 0.1, 0.11, 0.86)
        Text { id: tells; anchors.centerIn: parent; text: !box.c ? "" : Math.round(box.c.w) + " × " + Math.round(box.c.h) + (box.page.stage.pdf ? " pt" : ""); color: "#ffffff"; font { family: box.look.font; pixelSize: 11 } }
    }
}
