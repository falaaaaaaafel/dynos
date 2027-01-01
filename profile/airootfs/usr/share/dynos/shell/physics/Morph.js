.pragma library

// One shape becomes another. Whatever comes out of a point was a circle there, and the circle becomes a rounded rectangle: a menu, a
// folder of the Dock, a question, the open apps. It is first seen when most of that way is behind it, and fades in on the rest: a circle
// that is watched until it is a menu is a thing to wait for. The same law as Morph.hpp in the compositor, for the menus of all other apps.
//
// p is how far it has come of what is seen, 0 to 1; the first picture is that of BORN. Every edge goes the straight way from the circle
// to its place, so none ever turns back, and SET of that way is behind it at p = 0: q = SET + (1 − SET)·p.
// The corner is the half circle of the shorter side at first and the corner of the finished shape at last, and it stays round while
// the shape is small: r = (1 − q²)·s/2 + q²·R.
var BORN = 0.12, SET = 0.7
var SEED = 32                             // how wide the circle is, unless something that is there already becomes the shape: an icon, a button
// The glass is all there at CLEAR, and what is on it from FROM to UNTIL: it can be read long before the shape rests.
var CLEAR = 0.45, FROM = 0.05, UNTIL = 0.55

function between(a, b, p) { return a + (b - a) * p }
function smooth(t) { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t) }

// The corner of a shape that is on its way, q of it, to the radius `corner`. was: how round it was before, 1 for a circle and all that ends in half circles.
function round(q, width, height, corner, was) { return Math.max(0, Math.min(between(was * Math.min(width, height) / 2, corner, q * q), width / 2, height / 2)) }

// full: { width, height } of the finished shape with corners of the radius `corner`. from: { x, y, size }, the circle, seen from the
// upper left corner of the finished shape.
function at(p, full, corner, from) {
    var q = between(SET, 1, Math.max(0, Math.min(1, p))), size = Math.max(0, from.size)
    var left = between(from.x - size / 2, 0, q), top = between(from.y - size / 2, 0, q)
    var width = between(size, full.width, q), height = between(size, full.height, q)
    return { x: left, y: top, width: width, height: height, radius: round(q, width, height, corner, 1) }
}

// Out of which point a thing comes that belongs to another one, a submenu: out of its own edge there, `inward` of it, at the height of
// the hand. Never from below the hand: it would take the pointer from the row that it belongs to, and cover what is read there.
function beside(full, height, right, inward) { return { x: right ? full.width - inward : inward, y: Math.max(0, Math.min(full.height, height)) } }

// How much of what is on it is seen, and how large that is: it lies in the middle of the shape and fits into it at every moment, into its
// round corners too. From the corner of a box to the arc in it is 1 − 1/√2 of the radius along one side.
var CUT = 1 - Math.SQRT1_2
function glass(p) { return smooth(p / CLEAR) }
function ink(p) { return smooth((p - FROM) / (UNTIL - FROM)) }
function part(shape, full, corner) { return Math.min(1, fits(shape.width, shape.radius, full.width, corner, 2), fits(shape.height, shape.radius, full.height, corner, 2)) }
function fits(room, radius, full, corner, sides) { return Math.max(0, (room - sides * CUT * radius) / Math.max(1, full - sides * CUT * corner)) }
