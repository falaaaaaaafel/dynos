.pragma library

// The pictures of the windows of one app over its icon in the Dock: when they come, when they go, and how large they are.

const DWELL = 450                         // ms the pointer rests on an icon before they come: who only passes the Dock never sees them
const NEXT = 120                          // ms once they are there, for the icon beside it
const LEAVE = 260                         // ms to go from the icon up to them
const WIDE = 212                          // the largest picture, in pixels
const HIGH = 132
const NARROW = 92                         // below this nobody knows a window again
const PAD = 12                            // from the glass to what lies on it
const GAP = 10                            // between two
const AIR = 6                             // from the edge of a card to its picture
const HEAD = 26                           // the title above a picture

function waits(there) { return there ? NEXT : DWELL }

// Each window goes into a box of WIDE by HIGH as large as it fits. Where the row gets longer than there is room, all boxes shrink
// together, and what would be too narrow even then is counted at the end.
function lay(windows, most) {
    const n = windows.length, room = Math.max(NARROW, most - 2 * PAD), cell = NARROW + 2 * AIR
    const fits = Math.max(1, Math.floor((room + GAP) / (cell + GAP))), shown = n <= fits ? n : Math.max(1, fits - 1), more = n - shown
    const boxes = windows.slice(0, shown).map(w => Math.max(NARROW, Math.min(WIDE, HIGH / Math.max(1, w.h) * w.w)))
    const left = room - (shown - 1) * GAP - shown * 2 * AIR - (more ? GAP + cell : 0), all = boxes.reduce((a, b) => a + b, 0)
    const part = Math.min(1, left / Math.max(1, all)), cards = []
    const high = Math.round(HIGH * part)
    let x = PAD, tall = 0
    boxes.forEach((b, i) => {
        const w = windows[i], wide = Math.floor(b * part), scale = Math.min(wide / Math.max(1, w.w), high / Math.max(1, w.h))
        const card = { x: x, width: wide + 2 * AIR, w: Math.round(w.w * scale), h: Math.round(w.h * scale) }
        cards.push(card)
        tall = Math.max(tall, card.h)
        x += card.width + GAP
    })
    const rest = more ? { x: x, width: cell, count: more } : null
    return { cards: cards, rest: rest, high: tall, width: (rest ? x + cell : x - GAP) + PAD, height: HEAD + tall + AIR + 2 * PAD }
}

// The wheel goes through them and begins again at the other end.
function chosen(at, steps, count) { return count ? at < 0 ? steps > 0 ? 0 : count - 1 : ((at + steps) % count + count) % count : -1 }

// Where the glass lies: over the middle of the icon, or beside a Dock at the side, and never outside of the screen.
function place(icon, size, edge, clear, screen, top) {
    const within = (v, low, high) => Math.round(Math.max(low, Math.min(Math.max(low, high), v)))
    if (edge === "bottom") return { x: within(icon.x + icon.width / 2 - size.width / 2, 8, screen.width - size.width - 8), y: Math.round(screen.height - clear - size.height) }
    return { x: Math.round(edge === "left" ? clear : screen.width - clear - size.width), y: within(icon.y + icon.height / 2 - size.height / 2, top + 8, screen.height - size.height - 8) }
}
