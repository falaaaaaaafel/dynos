.pragma library

// What the Dock says about an app: its marks below the icon, its words above it, and what a click on it does. The marks go by an idea of
// Tepi (MIT, R. Revaldo Vabiansyah): one for each window, and longer ones below the app in front.

const DOT = 4                             // a mark, in pixels
const GAP = 3                             // between two of them
const LONG = 16                           // all marks of the app in front together, at least as long as this
const MOST = 3                            // more than that nobody counts at a glance
const NARROW = 36                         // an icon below this has room for one

function marksOf(one, base) { return one && one.running ? base < NARROW ? 1 : Math.max(1, Math.min(MOST, one.windows || 1)) : 0 }
function lengthOf(one, base) {
    const many = marksOf(one, base)
    return one && one.front ? Math.max(1.5 * DOT, (LONG - (many - 1) * GAP) / many) : DOT
}
function wordsOf(one) { return !one || one.kind !== "app" || !one.running ? "" : one.windows > 1 ? one.windows + " windows" : "Open" }

// A click on the app in front puts its windows away, unless it is the second one of a double click: the first has brought it to the front.
const TWICE = 400                         // ms
function putsAway(wanted, front, plain, since) { return wanted && front && plain && !(since < TWICE) }

// The keys at a click. The compositor says them (Compositor.qml) on another line than the click itself: a little before it or after. With
// a window below the Dock the click itself comes only when the button is up again (dynos/Hand.cpp).
const NEAR = 600                          // ms: a click takes no longer
function keysAt(held, pressed) { return held && held.at >= pressed - NEAR ? held.keys : 0 }

// What a file is held over for this long comes to the front, and takes the file then.
const HELD = 600                          // ms
function springs(one) { return !!one && one.kind === "app" && one.running === true && !one.front && !one.group }
