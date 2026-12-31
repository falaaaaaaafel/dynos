.pragma library

// The physics of dynOS: the same laws and constants as Newton.hpp in the compositor. Everything is a formula
// of time, solved exactly, so a movement is the same at 30, 60 or 120 frames per second.
// Lengths are logical pixels, times seconds, angles radians.

// The desktop is a world of its own size: an icon of the Dock (56 px) is 40 cm wide.
var METRE = 140

// amount: 0 is calm (nothing swings or slides), 1 as in the world outside. tempo: how much quicker than that large things are.
var world = { gravity: 9.80665, friction: 0.35, film: 0.16, restitution: 0.45, amount: 1, tempo: 1.6 }

var PLANETS = { Earth: 9.80665, Moon: 1.62, Mars: 3.72, Venus: 8.87, Jupiter: 24.79 }

function g() { return world.gravity * METRE }

// ---- on a spring: m·x'' + c·x' + k·x = 0 ----------------------------------------------
// softness: the period next to that of a pendulum of its own size. damping: ζ, below 1 it swings past its goal. What moves over the
// screen is solid: ζ = 1, at its place in a quarter of a second, and it stays there. Only a small thing under a finger gives a little.
var GLASS = { softness: 0.36, damping: 1 }
var GEL = { softness: 0.5, damping: 1 }
var RUBBER = { softness: 0.7, damping: 0.9 }
var STEEL = { softness: 0.3, damping: 1 }

// Large things are slow and small ones quick, by the root of their size. On a desk nobody wants to wait for the large ones: `tempo` makes
// them quicker, up to QUICK·tempo, and what is quicker than that by itself stays as it is. At 1.6 that is ω = 37/s: there in 0.18 s, and at
// most a fifth of the way from one picture to the next (ω/e at 60 Hz). Beyond that a movement is a leap.
var QUICK = 23
function springOf(size, material) {
    var period = material.softness * Math.sqrt(Math.max(size, 1) / g())
    var amount = Math.max(0, Math.min(1, world.amount))
    var own = 2 * Math.PI / period
    return { omega: Math.min(own * world.tempo, Math.max(own, QUICK * world.tempo)), zeta: 1 - (1 - material.damping) * amount }
}

// Where it is after t: started at x with speed v, its goal is 0.
function springAt(spring, x, v, t) {
    var w = spring.omega, z = spring.zeta
    if (z < 1 - 1e-6) {
        var d = w * Math.sqrt(1 - z * z), e = Math.exp(-z * w * t), b = (v + z * w * x) / d, c = Math.cos(d * t), s = Math.sin(d * t)
        return { x: e * (x * c + b * s), v: e * ((b * d - z * w * x) * c - (x * d + z * w * b) * s) }
    }
    if (z < 1 + 1e-6) {
        var e1 = Math.exp(-w * t), b1 = v + w * x
        return { x: e1 * (x + b1 * t), v: e1 * (b1 - w * (x + b1 * t)) }
    }
    var r = w * Math.sqrt(z * z - 1), p = -z * w + r, q = -z * w - r, a = (v - q * x) / (p - q), b2 = x - a
    return { x: a * Math.exp(p * t) + b2 * Math.exp(q * t), v: a * p * Math.exp(p * t) + b2 * q * Math.exp(q * t) }
}

// ---- sliding: v' = −μg − v/τ -----------------------------------------------------------
function slideOf(speed) { return { speed: speed, push: world.friction * g(), tau: world.film } }
function slideEnds(s) { return s.speed <= 0 ? 0 : s.tau * Math.log(1 + s.speed / (s.push * s.tau)) }
function slideAt(s, t) {
    t = Math.max(0, Math.min(t, slideEnds(s)))
    var e = Math.exp(-t / s.tau), f = s.speed + s.push * s.tau
    return { x: f * s.tau * (1 - e) - s.push * s.tau * t, v: f * e - s.push * s.tau }
}

// ---- falling and bouncing ----------------------------------------------------------------
// Speed that brings a thing up to `height`.
function jumpTo(height) { return Math.sqrt(2 * g() * Math.max(height, 0)) }

// Height above the ground after t, thrown up with `speed`, keeping `restitution` of its speed at each impact.
// `hits` counts the impacts so far, `impact` is the speed of the last one.
function bounceAt(speed, restitution, t) {
    var v = speed, hits = 0
    while (v > 4) {
        var air = 2 * v / g()
        if (t < air)
            return { y: v * t - g() * t * t / 2, v: v - g() * t, hits: hits, impact: hits ? v / restitution : 0, done: false }
        t -= air
        v *= restitution
        ++hits
        if (restitution <= 0)
            break
    }
    return { y: 0, v: 0, hits: hits, impact: 0, done: true }
}

// A thrown thing: position after t.
function throwAt(vx, vy, t) { return { x: vx * t, y: vy * t + g() * t * t / 2 } }

// A thing that lands is squashed and keeps its volume: how tall it is for a deformation `d` (−: flat).
function squash(d) {
    var tall = Math.max(0.55, Math.min(1.45, 1 + d))
    return { tall: tall, wide: 1 / tall }
}

// ---- two things hit each other ---------------------------------------------------------
// Speeds afterwards; momentum is kept, energy by the restitution.
function collide(m1, v1, m2, v2, restitution) {
    var centre = (m1 * v1 + m2 * v2) / (m1 + m2), closing = restitution * (v1 - v2) / (m1 + m2)
    return [centre - m2 * closing, centre + m1 * closing]
}

// ---- hanging from a point that moves: θ'' = −(g/L)·sin θ − (a/L)·cos θ − 2ζω·θ' -----------
// One step for a pendulum of length L whose hook accelerates by (ax, ay); y points down. Runge-Kutta, at most 4 ms.
function swing(state, length, ax, ay, damping, dt) {
    var th = state.angle, om = state.speed, l = Math.max(length, 1), w = Math.sqrt(g() / l)
    var f = function (a, s) { return -((g() - ay) / l) * Math.sin(a) - (ax / l) * Math.cos(a) - 2 * damping * w * s }
    for (var left = Math.min(dt, 0.1); left > 1e-6;) {
        var h = Math.min(left, 0.004)
        left -= h
        var k1 = f(th, om), k2 = f(th + om * h / 2, om + k1 * h / 2), k3 = f(th + (om + k1 * h / 2) * h / 2, om + k2 * h / 2), k4 = f(th + (om + k2 * h / 2) * h, om + k3 * h)
        th += om * h + (k1 + k2 + k3) * h * h / 6
        om += (k1 + 2 * k2 + 2 * k3 + k4) * h / 6
    }
    return { angle: th, speed: om }
}

// ---- a pendulum, exactly, for any angle ----------------------------------------------
// Jacobi's elliptic functions by the arithmetic-geometric mean. k: sin(amplitude / 2).
function quarter(k) {
    var a = 1, b = Math.sqrt(1 - k * k)
    for (var i = 0; i < 8; ++i) {
        var next = (a + b) / 2
        b = Math.sqrt(a * b)
        a = next
    }
    return Math.PI / (2 * a)
}
function sn(u, k) {
    var a = [1], c = [k], b = Math.sqrt(1 - k * k), n = 0
    while (Math.abs(c[n]) > 1e-12 && n < 12) {
        a.push((a[n] + b) / 2)
        c.push((a[n] - b) / 2)
        b = Math.sqrt(a[n] * b)
        ++n
    }
    var phi = Math.pow(2, n) * a[n] * u
    for (; n > 0; --n)
        phi = (phi + Math.asin(c[n] / a[n] * Math.sin(phi))) / 2
    return Math.sin(phi)
}
function pendulumPeriod(length, amplitude) { return 4 * quarter(Math.sin(amplitude / 2)) * Math.sqrt(length / g()) }
// Let go at `amplitude`: the angle after t.
function pendulumAt(length, amplitude, t) {
    var k = Math.sin(amplitude / 2)
    return 2 * Math.asin(k * sn(t * Math.sqrt(g() / length) + quarter(k), k))
}

// Newton's cradle with equal balls: only the outer ones move, in turns. Angles of [first, last]; outwards is
// negative for the first and positive for the last. `keeps`: amplitude left after each impact.
function cradleAt(length, amplitude, t, keeps) {
    var half = pendulumPeriod(length, amplitude) / 2
    var first = half / 2 // the first ball is let go from its highest point
    if (t < first)
        return [-pendulumAt(length, amplitude, t), 0, 0]
    var swings = Math.floor((t - first) / half), at = (t - first) - swings * half
    var size = amplitude * Math.pow(keeps, swings + 1), now = Math.abs(pendulumAt(length, Math.max(size, 1e-4), at * pendulumPeriod(length, Math.max(size, 1e-4)) / (2 * half) + pendulumPeriod(length, Math.max(size, 1e-4)) / 4))
    return swings % 2 ? [-now, 0, swings + 1] : [0, now, swings + 1]
}
