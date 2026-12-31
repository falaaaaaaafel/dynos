.pragma library

// One shape becomes another. Whatever comes out of a point is born there as a circle, and the circle becomes a rounded rectangle:
// a menu, a folder of the Dock, a question. The same law as Morph.hpp in the compositor, for the menus of all other apps.
//
// p is how far it has come, 0 to 1. Up to BORN there is only the circle: it comes out of nothing, about its middle, and goes back
// there. From then on, with q = (p − BORN)/(1 − BORN), every edge goes the straight way from the circle to its place, so none ever
// turns back.
// The corner is the half circle of the shorter side at first and the corner of the finished shape at last, and it stays round while
// the shape is small: r = (1 − q²)·s/2 + q²·R.
var BORN = 0.08
var SEED = 32                             // how wide the circle is, unless something that is there already becomes the shape: an icon, a button
// What is on it comes when there is room for it, and is gone before the shape closes.
var FROM = 0.6, UNTIL = 0.95

function between(a, b, p) { return a + (b - a) * p }
function smooth(t) { t = Math.max(0, Math.min(1, t)); return t * t * (3 - 2 * t) }

// full: { width, height } of the finished shape with corners of the radius `corner`. from: { x, y, size }, the circle, seen from the
// upper left corner of the finished shape.
function at(p, full, corner, from) {
    var q = Math.max(0, Math.min(1, (p - BORN) / (1 - BORN)))
    var size = Math.max(0, from.size) * Math.max(0, Math.min(1, p / BORN))
    var left = between(from.x - size / 2, 0, q), top = between(from.y - size / 2, 0, q)
    var width = between(size, full.width, q), height = between(size, full.height, q)
    return { x: left, y: top, width: width, height: height, radius: Math.min(between(Math.min(width, height) / 2, corner, q * q), width / 2, height / 2) }
}

// How much of what is on it is seen, and how large that is: it fits into the shape at every moment, in the middle of it.
function ink(p) { return smooth((p - FROM) / (UNTIL - FROM)) }
function part(shape, full) { return Math.min(shape.width / Math.max(1, full.width), shape.height / Math.max(1, full.height)) }
