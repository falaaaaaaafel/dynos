.pragma library

// How much of the screen a panel has to be.

const SHADOW = 40                         // around a pane (look/Pane.qml), in pixels

// Whole pixels on the screen, with the shadow.
function panel(r, screen) {
    const x = Math.max(0, Math.floor(r.left - SHADOW)), y = Math.max(0, Math.floor(r.top - SHADOW))
    return { x: x, y: y, width: Math.max(1, Math.min(screen.width, Math.ceil(r.right + SHADOW)) - x), height: Math.max(1, Math.min(screen.height, Math.ceil(r.bottom + SHADOW)) - y) }
}
