.pragma library
// How a portrait of a window lies in its buffer. For this shell the compositor draws a window as it is on the desktop, with its bar, its glass,
// its corners and its shadow, and with AIR on each side, in whole pixels (packages/hyprland/dynos/OverviewLaw.hpp has the same).

var AIR = 48 // of the desktop

function air(dots) { return Math.round(AIR * dots) }

// Whether a picture of this size is a portrait of a window that is so large on the desktop. What an app draws alone is smaller.
function is(width, height, wide, high, dots) {
    return dots > 0 && Math.abs(width - 2 * air(dots) - wide * dots) < 2 && Math.abs(height - 2 * air(dots) - high * dots) < 2
}

// Where the portrait goes for a window that has shrunk to `part` and rests at left, up when it has not. Then each of its pixels is one of the
// screen: no edge gets soft in the moment in which it takes the place of the window.
function laid(width, height, left, up, part, dots) {
    const side = at => Math.round(at * dots) / dots - at - air(dots) / dots
    return { x: side(left) * part, y: side(up) * part, width: width / dots * part, height: height / dots * part }
}
