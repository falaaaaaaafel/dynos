.pragma library
.import "../../shell/physics/Newton.js" as Newton

// The playhead as a thing with weight. Let go in a hurry, it rolls on along its rail until friction has used up its speed:
// v' = −μg − v/τ, solved in Newton.js. Chapters and cuts are notches in the rail. A notch holds what comes to it with less
// energy than friction takes on HOLD pixels, v² < 2·μg·HOLD, and a spring draws it into the middle. The ends of the rail are
// walls that take all of its speed.
const HOLD = 14
const LEAST = 90                          // pixels per second: slower than this it was put down, not thrown

function capture() { return Math.sqrt(2 * Newton.world.friction * Newton.g() * HOLD) }

// `marks`: where the notches are. Null if it does not roll at all.
function start(x, v, marks, width) {
    if (Newton.world.amount <= 0 || Math.abs(v) < LEAST || !(width > 0)) return null
    return { x: x, from: x, way: Math.sign(v), run: Newton.slideOf(Math.abs(v) * Math.min(1, Newton.world.amount)), t: 0, marks: marks.slice().sort((a, b) => a - b), width: width, caught: -1, done: false }
}
function step(s, dt) {
    if (s.done) return s
    s.t += dt
    if (s.caught >= 0) {
        const now = Newton.springAt(s.spring, s.away, s.speed, s.t)
        s.x = Math.max(0, Math.min(s.width, s.caught + now.x))
        if (Math.abs(now.x) < 0.25 && Math.abs(now.v) < 6) { s.x = s.caught; s.done = true }
        return s
    }
    const now = Newton.slideAt(s.run, s.t), to = s.from + s.way * now.x, slow = now.v < capture()
    const met = s.marks.filter(m => s.way > 0 ? m > s.x && m <= to : m < s.x && m >= to)
    const over = s.t >= Newton.slideEnds(s.run), near = over ? s.marks.find(m => Math.abs(m - to) < HOLD / 2) : undefined
    const mark = slow && met.length ? (s.way > 0 ? met[0] : met[met.length - 1]) : near
    if (mark !== undefined) {
        s.caught = mark
        s.away = to - mark
        s.speed = s.way * now.v
        s.spring = Newton.springOf(40, Newton.STEEL)
        s.t = 0
        s.x = to
    } else if (to <= 0 || to >= s.width) {
        s.x = to <= 0 ? 0 : s.width
        s.done = true
    } else {
        s.x = to
        s.done = over
    }
    return s
}

// How fast the hand was when it let go: over the last tenth of a second. `trail`: [{ t: ms, x }].
function speedOf(trail, now) {
    const seen = trail.filter(p => now - p.t < 100)
    if (seen.length < 2) return 0
    const a = seen[0], b = seen[seen.length - 1]
    return b.t - a.t < 8 ? 0 : (b.x - a.x) / ((b.t - a.t) / 1000)
}
