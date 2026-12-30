import QtQuick
import "../look"
import "../look/EdgeFade.js" as EdgeFade
import "../physics/Newton.js" as Newton

// Scrolling with weight. The page follows the fingers; let go, it slides on until friction stops it, and at its end
// it is a mass on a spring that carries it back. Where it goes on out of sight, its edge blurs (EdgeBlur). For lists:
// Scroller { anchors.fill: list; view: list }
Item {
    id: scroller
    required property Flickable view
    property bool sideways: false
    property bool covered: before > 0     // its beginning goes on below a bar, which blurs it (AppFrame)
    property bool edged: true
    readonly property real before: sideways ? view.leftMargin : view.topMargin
    readonly property bool moving: clock.running
    readonly property real most: Math.max(0, before + (sideways ? view.contentWidth + view.rightMargin - view.width : view.contentHeight + view.bottomMargin - view.height))
    readonly property real origin: (sideways ? view.originX : view.originY) - before
    property real speed: 0                // pixels per second
    property var slide: null
    property var marks: []                // where the fingers were in the last tenth of a second

    function place() { return (sideways ? view.contentX : view.contentY) - origin }
    function put(to) { if (sideways) view.contentX = to + origin; else view.contentY = to + origin }

    // Past the end the page resists: it follows less and less, as rubber does.
    function follow(by) {
        const at = place(), out = at < 0 ? -at : at > most ? at - most : 0
        put(at + (out > 0 && (at < 0) === (by < 0) ? by / Math.pow(1 + out / 60, 2) : by))
    }
    function push(v) {                    // a push from a key or a click, v in pixels per second
        speed = v
        slide = { from: place(), way: Math.sign(v), run: Newton.slideOf(Math.abs(v)), t: 0 }
        clock.start()
    }
    function stop() { clock.stop(); slide = null; speed = 0 }
    function glideTo(to) {                // to a place, on a spring
        slide = { goal: Math.max(0, Math.min(most, to)), x: place() - Math.max(0, Math.min(most, to)), v: speed, t: 0 }
        clock.start()
    }

    WheelHandler {
        target: null
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: scroller.sideways ? Qt.Horizontal : Qt.Vertical
        onWheel: e => {
            const fine = scroller.sideways ? e.pixelDelta.x : e.pixelDelta.y, notch = scroller.sideways ? e.angleDelta.x : e.angleDelta.y
            if (e.phase === Qt.ScrollEnd) {
                scroller.letGo()
            } else if (fine !== 0 && e.phase !== Qt.ScrollMomentum) {
                const now = Date.now()
                clock.stop()
                scroller.slide = null
                scroller.follow(-fine)
                scroller.marks = scroller.marks.filter(m => now - m.t < 100).concat([{ t: now, d: -fine }])
                late.restart()
            } else if (notch !== 0) {
                // A wheel gives a push for each notch: enough to slide 60 pixels.
                scroller.push(Math.max(-9000, Math.min(9000, (Math.sign(scroller.speed) === -Math.sign(notch) ? scroller.speed : 0) - notch / 120 * 620)))
            }
        }
    }
    Timer { id: late; interval: 90; onTriggered: scroller.letGo() } // a trackpad that does not say when it is over

    function letGo() {
        late.stop()
        const now = Date.now(), seen = marks.filter(m => now - m.t < 100)
        marks = []
        const v = seen.length > 1 ? seen.reduce((a, m) => a + m.d, 0) / Math.max(0.016, (now - seen[0].t) / 1000) : 0
        if (Math.abs(v) > 40 || place() < 0 || place() > most)
            push(v)
    }

    FrameAnimation {
        id: clock
        onTriggered: {
            const s = scroller.slide
            if (!s) return clock.stop()
            s.t += Math.min(clock.frameTime, 0.05)
            if (s.goal === undefined) {
                const now = Newton.slideAt(s.run, s.t), at = s.from + s.way * now.x
                scroller.speed = s.way * now.v
                scroller.put(at)
                if (at < 0 || at > scroller.most) { // the end: the rest of the speed goes into the spring
                    const goal = at < 0 ? 0 : scroller.most
                    scroller.slide = { goal: goal, x: at - goal, v: Math.max(-2500, Math.min(2500, scroller.speed)), t: 0 }
                } else if (s.t >= Newton.slideEnds(s.run))
                    scroller.stop()
            } else {
                const now = Newton.springAt(Newton.springOf(220, Newton.STEEL), s.x, s.v, s.t)
                scroller.speed = now.v
                scroller.put(s.goal + now.x)
                if (Math.abs(now.x) < 0.3 && Math.abs(now.v) < 8) {
                    scroller.put(s.goal)
                    scroller.stop()
                }
            }
        }
    }

    Rectangle {                           // where you are, only while it moves
        readonly property real share: scroller.most > 0 ? (scroller.sideways ? scroller.view.width / scroller.view.contentWidth : scroller.view.height / scroller.view.contentHeight) : 1
        readonly property real run: (scroller.sideways ? parent.width : parent.height) - 6
        readonly property real out: Math.max(0, -scroller.at, scroller.at - scroller.most)
        readonly property real length: Math.max(24, run * share - out)
        readonly property real where: 3 + (run - length) * Math.max(0, Math.min(1, scroller.at / Math.max(1, scroller.most)))
        x: scroller.sideways ? where : parent.width - 9
        y: scroller.sideways ? parent.height - 9 : where
        width: scroller.sideways ? length : 6
        height: scroller.sideways ? 6 : length
        radius: 3
        color: Qt.rgba(0.5, 0.5, 0.5, 0.55)
        opacity: scroller.most > 0 && (scroller.moving || scroller.marks.length > 0) ? 1 : 0
        Behavior on opacity { NumberAnimation { duration: 300 } }
    }
    readonly property real at: (sideways ? view.contentX : view.contentY) - origin
    readonly property real seen: sideways ? view.width : view.height
    readonly property real whole: EdgeFade.lengthOf(seen)
    readonly property var edges: EdgeFade.edges(seen + most, seen, at, whole)
    Component { id: blur; EdgeBlur { horizontal: scroller.sideways; start: scroller.covered ? 0 : scroller.edges.start; end: scroller.edges.end; full: scroller.whole } }
    Binding { target: scroller.view.layer; property: "enabled"; value: scroller.edged && scroller.most > 1 }
    Component.onCompleted: {
        view.interactive = false
        view.boundsMovement = Flickable.FollowBoundsBehavior
        view.layer.smooth = true
        view.layer.effect = blur
    }
}
