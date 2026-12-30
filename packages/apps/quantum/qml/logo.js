.pragma library

// The logo of dynOS, in units of itself: 100 high and wide, y goes down.
const UPPER = 6.5, LOWER = 93.5, LEFT = 14, RIGHT = 86        // the pill begins, the body ends
const MIDDLE = 57.5, REACH = 29, POWER = 3.022, BITE = 13.75  // the corner is that of every window
const PILL = { width: 27.5, height: 8.5 }

function body(unit) {                                         // pixels for each unit
    const at = (a, b) => (a * unit).toFixed(2) + " " + (b * unit).toFixed(2), points = []
    for (const [sx, sy] of [[1, 1], [-1, 1], [-1, -1], [1, -1]])
        for (let i = 0; i <= 48; ++i) {
            const t = (sx * sy > 0 ? i : 48 - i) / 48 * Math.PI / 2, e = 2 / POWER
            const x = 50 + sx * (36 - REACH + REACH * Math.pow(Math.cos(t), e)), y = MIDDLE + sy * (36 - REACH + REACH * Math.pow(Math.sin(t), e))
            if (Math.hypot(x - RIGHT, y - MIDDLE) > BITE) points.push(at(x, y))
        }
    return "M" + at(85.91, 71.24) + "L" + points.join("L") + "L" + at(85.91, 43.76) + "A" + BITE * unit + " " + BITE * unit + " 0 0 0 " + at(85.91, 71.24) + "Z"
}
