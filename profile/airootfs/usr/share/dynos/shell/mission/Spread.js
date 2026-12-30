.pragma library

// Where windows go when all of them are shown at once. They stay in reading order, so each is found near where it was. Of
// all numbers of rows the one is taken that shows them largest: a row of k windows with the widths w_i and the height h
// has the scale min((W − gaps) / Σ w_i·(h/h_i), 1), and the rows share the height.
function rows(windows, count) {
    const byHeight = windows.slice().sort((a, b) => (a.y + a.h / 2) - (b.y + b.h / 2)), out = []
    for (let i = 0; i < count; ++i)
        out.push(byHeight.slice(Math.round(i * windows.length / count), Math.round((i + 1) * windows.length / count)).sort((a, b) => (a.x + a.w / 2) - (b.x + b.w / 2)))
    return out
}

function spread(windows, area, gap) {
    let best = null
    for (let n = 1; n <= Math.min(windows.length, 6); ++n) {
        const all = rows(windows, n), high = (area.h - gap * (n - 1)) / n
        // One scale for all, as if they were moved back from the eye: a large window stays larger than a small one.
        let scale = 0.92
        for (const row of all) scale = Math.min(scale, (area.w - gap * (row.length - 1)) / row.reduce((s, w) => s + w.w, 0), high / Math.max.apply(null, row.map(w => w.h)))
        if (!best || scale > best.scale) best = { scale: scale, rows: all }
    }
    const places = {}
    if (!best) return places
    const tall = best.rows.map(row => best.scale * Math.max.apply(null, row.map(w => w.h)))
    let y = area.y + (area.h - tall.reduce((a, b) => a + b, 0) - gap * (best.rows.length - 1)) / 2
    best.rows.forEach((row, i) => {
        let x = area.x + (area.w - row.reduce((s, w) => s + w.w * best.scale, 0) - gap * (row.length - 1)) / 2
        for (const w of row) {
            places[w.address] = { x: x, y: y + (tall[i] - w.h * best.scale) / 2, w: w.w * best.scale, h: w.h * best.scale }
            x += w.w * best.scale + gap
        }
        y += tall[i] + gap
    })
    return places
}

// Out of the way, for the desktop: each window leaves over the edge that is nearest to its middle.
function aside(windows, area, rest) {
    const places = {}
    for (const w of windows) {
        const left = w.x + w.w / 2 - area.x, up = w.y + w.h / 2 - area.y, right = area.w - left, down = area.h - up, least = Math.min(left, up, right, down)
        places[w.address] = { x: least === left ? area.x - w.w + rest : least === right ? area.x + area.w - rest : w.x, y: least === left || least === right ? w.y : least === up ? area.y - w.h + rest : area.y + area.h - rest, w: w.w, h: w.h }
    }
    return places
}
