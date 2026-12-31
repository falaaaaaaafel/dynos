.pragma library

// How much of the screen a panel has to be, so that everything that will open on it finds room.

const SHADOW = 40                         // around a pane (look/Pane.qml), in pixels
const ROW = 24, LINE = 11, RIM = 5        // of a menu (kit/MenuSheet.qml)

function tall(items) { return items.reduce((sum, i) => sum + (i.line ? LINE : ROW), 2 * RIM) }

// At most this wide: with marks and pictures before every label, whether there are any or not.
function wide(items, measure) { return Math.max(150, Math.min(420, Math.ceil(items.reduce((most, i) => i.line ? most : Math.max(most, measure(i.label || "") + measure(i.key || "")), 0)) + 24 + 23 + 28 + 24 + 14)) }

// A menu with its corner at x, y and all menus that can open from it. A menu opens to the right, or to the left where there is no
// room; how wide it is, is only known to be at most `wide`, so where it is close both sides are kept. screen: { width, height }.
function menu(items, x, y, width, height, screen, measure) {
    let left = x, top = y, right = x + width, bottom = y + height, at = y + RIM
    for (const item of items) {
        if (item.items || item.load) {
            const w = item.items ? wide(item.items, measure) : 420, h = item.items ? Math.min(screen.height - 60, tall(item.items)) : screen.height - 8 // what is loaded is not known yet
            const from = Math.max(4, Math.min(screen.height - h - 4, at)), sides = [x + width - 6]
            if (sides[0] + w > screen.width - 4) sides.push(x - w + 6)
            for (const side of sides) {
                const r = menu(item.items || [], side, from, w, h, screen, measure)
                left = Math.min(left, r.left); top = Math.min(top, r.top); right = Math.max(right, r.right); bottom = Math.max(bottom, r.bottom)
            }
        }
        at += item.line ? LINE : ROW
    }
    return { left: left, top: top, right: right, bottom: bottom }
}

// Whole pixels on the screen, with the shadow.
function panel(r, screen) {
    const x = Math.max(0, Math.floor(r.left - SHADOW)), y = Math.max(0, Math.floor(r.top - SHADOW))
    return { x: x, y: y, width: Math.max(1, Math.min(screen.width, Math.ceil(r.right + SHADOW)) - x), height: Math.max(1, Math.min(screen.height, Math.ceil(r.bottom + SHADOW)) - y) }
}
