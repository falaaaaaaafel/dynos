import QtQuick
import "../../shell/physics/Newton.js" as Newton

// A sheet that is pushed about on a table: it follows the hand, slides on until friction stops it, and at its edges it is a mass on a
// spring. The same laws as the kit's Scroller, but in every direction at once.
QtObject {
    id: glide
    property real x: 0
    property real y: 0
    property real mostX: 0
    property real mostY: 0
    property real vx: 0                   // pixels per second
    property real vy: 0
    readonly property bool moving: clock.running
    property var slide: null              // free: where it began and how fast
    property var pull: [null, null]       // on a spring: { goal, x, v, t } for each direction
    property var marks: []

    function resist(at, most, by) { const out = at < 0 ? -at : at > most ? at - most : 0; return out > 0 && (at < 0) === (by < 0) ? by / Math.pow(1 + out / 60, 2) : by }
    function follow(dx, dy) {             // with the hand; past the edge it follows less and less
        clock.stop()
        slide = null
        pull = [null, null]
        x += resist(x, mostX, dx)
        y += resist(y, mostY, dy)
        const now = Date.now()
        marks = marks.filter(m => now - m.t < 90).concat([{ t: now, x: dx, y: dy }])
    }
    function letGo() {
        const now = Date.now(), seen = marks.filter(m => now - m.t < 90)
        marks = []
        const time = seen.length > 1 ? Math.max(0.016, (now - seen[0].t) / 1000) : 0
        push(time ? seen.reduce((a, m) => a + m.x, 0) / time : 0, time ? seen.reduce((a, m) => a + m.y, 0) / time : 0)
    }
    function push(px, py) {
        const speed = Math.min(9000, Math.hypot(px, py))
        const out = v => v < 0 || v > 0 ? v : 0
        vx = speed > 40 ? px : 0
        vy = speed > 40 ? py : 0
        slide = speed > 40 ? { x: x, y: y, ux: out(px) / Math.hypot(px, py), uy: out(py) / Math.hypot(px, py), run: Newton.slideOf(speed), t: 0 } : null
        pull = [edge(x, mostX, slide ? 0 : vx), edge(y, mostY, slide ? 0 : vy)]
        if (slide || pull[0] || pull[1]) clock.start()
    }
    function edge(at, most, v) { const goal = at < 0 ? 0 : at > most ? most : NaN; return isNaN(goal) ? null : { goal: goal, x: at - goal, v: Math.max(-2500, Math.min(2500, v)), t: 0 } }
    function glideTo(tx, ty) {
        const gx = Math.max(0, Math.min(mostX, tx)), gy = Math.max(0, Math.min(mostY, ty))
        slide = null
        pull = [{ goal: gx, x: x - gx, v: vx, t: 0 }, { goal: gy, x: y - gy, v: vy, t: 0 }]
        clock.start()
    }
    function put(tx, ty) { stop(); x = Math.max(0, Math.min(mostX, tx)); y = Math.max(0, Math.min(mostY, ty)) }
    function shift(dx, dy) {              // the table itself has moved: what slides goes on sliding
        if (slide) slide = Object.assign({}, slide, { x: slide.x + dx, y: slide.y + dy })
        pull = pull.map((p, i) => p ? Object.assign({}, p, { goal: Math.max(0, Math.min(i ? mostY : mostX, p.goal + (i ? dy : dx))) }) : null)
        x += dx
        y += dy
    }
    function stop() { clock.stop(); slide = null; pull = [null, null]; vx = 0; vy = 0; marks = [] }

    property FrameAnimation clock: FrameAnimation {
        id: clock
        onTriggered: {
            const dt = Math.min(clock.frameTime, 0.05), s = glide.slide
            let busy = false
            if (s) {
                s.t += dt
                const now = Newton.slideAt(s.run, s.t)
                glide.vx = s.ux * now.v
                glide.vy = s.uy * now.v
                if (!glide.pull[0]) glide.x = s.x + s.ux * now.x
                if (!glide.pull[1]) glide.y = s.y + s.uy * now.x
                // What reaches an edge gives the rest of its speed to the spring there; the other direction slides on.
                const a = glide.pull[0] || glide.edge(glide.x, glide.mostX, glide.vx), b = glide.pull[1] || glide.edge(glide.y, glide.mostY, glide.vy)
                glide.pull = [a, b]
                if (s.t >= Newton.slideEnds(s.run)) glide.slide = null; else busy = true
            }
            const spring = Newton.springOf(220, Newton.STEEL)
            for (let i = 0; i < 2; ++i) {
                const p = glide.pull[i]
                if (!p) continue
                p.t += dt
                const now = Newton.springAt(spring, p.x, p.v, p.t), done = Math.abs(now.x) < 0.3 && Math.abs(now.v) < 8, at = p.goal + (done ? 0 : now.x)
                if (i === 0) { glide.x = at; glide.vx = done ? 0 : now.v } else { glide.y = at; glide.vy = done ? 0 : now.v }
                if (done) { const rest = glide.pull.slice(); rest[i] = null; glide.pull = rest } else busy = true
            }
            if (!busy) glide.stop()
        }
    }
}
