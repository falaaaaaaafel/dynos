.pragma library

// Where a menu lies, and where the pointer goes. All of it in one dimension or in plain points, so that it can be tried without a window.

// The left edge of a menu that opens at `at`, in a room of the width `room`. It opens to the right of the pointer, or to its left where
// there is no room, and is never pushed over it: a row below a pointer that has not moved yet would be lit, and its submenu would open.
function across(at, wide, room, edge, left) {
    var right = at + wide <= room - edge, other = at - wide >= edge
    return Math.round(Math.max(edge, Math.min(room - wide - edge, left ? (other || !right ? at - wide : at) : right || !other ? at : at - wide)))
}
// Its upper edge. Where there is no room below it goes up as far as it has to, as on a Mac. up: it hangs above `at`, or from `past` below that.
function down(at, high, room, edge, up, past) {
    var top = !up ? at : at - high >= edge || !past ? at - high : at + past
    return Math.round(Math.max(edge, Math.min(room - high - edge, top)))
}
// Whether a submenu of this width opens to the left of a menu from `from` to `to`. It goes the way the menus before it went for as long as there is room.
function leftOf(from, to, wide, room, edge, left) {
    var right = to + wide <= room - edge, other = from - wide >= edge
    return right === other ? (right ? left : from > room - to) : other
}

// A pointer on its way from a row to the submenu of that row crosses other rows. It is on its way for as long as it moves into the
// triangle between where it was and the near edge of the submenu, a little longer than that edge.
function aims(was, is, near, top, bottom) {
    var way = near - was.x, step = is.x - was.x
    if (way * step <= 0) return false                          // it stands, or goes away from there
    var part = Math.min(1, step / way), slack = 12
    return is.y >= was.y + (top - slack - was.y) * part && is.y <= was.y + (bottom + slack - was.y) * part
}
