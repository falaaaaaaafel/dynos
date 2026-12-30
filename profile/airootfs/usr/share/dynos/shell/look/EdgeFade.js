.pragma library

// ========================================
// EDGE FADE: SCROLL-EDGE MASK GEOMETRY (R57)
// ========================================
//
// A scrolling view dissolves at an edge only while more content lies past
// it, and the edge grows with the distance to that end (0 at the end itself,
// the full length `fade` pixels before it), so it never pops in. Pure and
// unit-tested (tests/unit/edge-fade.test.cjs); EdgeBlur.qml draws it.
//
// Lengths are along the scroll axis: `content` is the content length,
// `view` the visible length, `offset` how far it is scrolled from the start.
//
// How it looks follows from one thought: frosted glass that lies on the page
// and rises towards the edge. u is 0 where it touches the page and 1 at the
// edge. The gap grows with u, and light that leaves the frost at an angle
// lands further away the larger the gap is, so the page is spread with a
// normal distribution of the width spread(fade) * u. The frost lets
// exp(-FROST * u * u) of the light through (Beer and Lambert), scaled so that
// 1 - DIM of it is left at the edge.

var LONGEST = 36            // a row of a list disappears within its own height
var SHARE = 1 / 6           // and an edge is never more than a sixth of a view
var DIM = 0.96
var FROST = 3.2
var WORDS = 28              // the frost below the title of a window: in the middle of its second line (37 of 52 px) a tenth of the page is left

// The length of a whole edge of a view.
function lengthOf(view) {
    return Math.max(1, Math.min(LONGEST, finite(view) * SHARE))
}

// The width of the distribution at the very edge: strokes of letters (1.5 px)
// and the gaps between lines (18 px) are gone there, three times the width
// stays within the edge itself.
function spread(fade) {
    return finite(fade) / 6
}

// How much of the light comes through at u.
function light(u) {
    var deep = clamp(finite(u), 0, 1)
    return 1 - DIM * (1 - Math.exp(-FROST * deep * deep)) / (1 - Math.exp(-FROST))
}

function clamp(value, low, high) {
    return Math.max(low, Math.min(high, value))
}

function finite(value) {
    var n = Number(value)
    return isFinite(n) ? n : 0
}

// The fade at one edge, `distance` pixels before the content ends there.
// Never more than half the view, so the two fades cannot overlap.
function fadeLength(distance, fade, view) {
    var size = Math.max(1, finite(fade))
    return clamp(finite(distance) / size, 0, 1) * Math.min(size, Math.max(0, finite(view)) / 2)
}

// Does the content overflow (by more than a rounding pixel)?
function overflows(content, view) {
    return finite(content) > finite(view) + 1
}

// { start, end }: the fade lengths at both edges.
function edges(content, view, offset, fade) {
    if (!overflows(content, view))
        return { start: 0, end: 0 }

    var scrolled = clamp(finite(offset), 0, finite(content) - finite(view))

    return {
        start: fadeLength(scrolled, fade, view),
        end: fadeLength(finite(content) - finite(view) - scrolled, fade, view)
    }
}

// The offset that shows the item from `itemStart` to `itemEnd` clear of the
// fades: a selection moved with the keyboard never sits in a half-faded
// edge. At the very ends there is no fade, so the item may touch the edge.
// Returns the current offset when the item is already clear.
function clearOffset(itemStart, itemEnd, view, offset, content, fade) {
    var longest = Math.max(0, finite(content) - finite(view))
    var current = clamp(finite(offset), 0, longest)
    var margin = Math.min(Math.max(0, finite(fade)), finite(view) / 2)
    var start = finite(itemStart)
    var end = finite(itemEnd)
    var next = current

    if (start - next < margin)
        next = start - margin
    else if (end - next > finite(view) - margin)
        next = end - finite(view) + margin

    return clamp(next, 0, longest)
}
