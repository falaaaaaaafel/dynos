.pragma library

// Where everything lies in a view: groups below each other, each with its heading, and in them rows of `across` cells.
// Only numbers, so a folder of 50 000 files costs no more than its groups.

// o: { sections: [{ title, first, count }], count, width, across, cell (its height), heading, top, bottom, side }
function plan(o) {
    const groups = []
    let y = o.top
    for (const s of o.sections.length ? o.sections : [{ title: "", first: 0, count: o.count }]) {
        const start = y + (s.title ? o.heading : 0), end = start + Math.ceil(s.count / o.across) * o.cell
        groups.push({ title: s.title, first: s.first, count: s.count, head: y, y: start, end: end })
        y = end
    }
    return { groups: groups, count: o.count, across: o.across, cell: o.cell, side: o.side, pitch: Math.max(1, (o.width - 2 * o.side) / o.across), height: y + o.bottom }
}

function groupAt(p, i) {                  // the one that has the i-th
    let low = 0, high = p.groups.length - 1
    while (low < high) { const mid = (low + high + 1) >> 1; if (p.groups[mid].first <= i) low = mid; else high = mid - 1 }
    return p.groups[low]
}
function place(p, i) {
    const g = groupAt(p, i), n = i - g.first
    return Qt.point(p.side + n % p.across * p.pitch, g.y + Math.floor(n / p.across) * p.cell)
}
function at(p, x, y) {                    // the cell at a point, or −1
    const column = Math.floor((x - p.side) / p.pitch)
    if (column < 0 || column >= p.across) return -1
    const g = p.groups.find(g => y >= g.y && y < g.end)
    const i = g ? Math.floor((y - g.y) / p.cell) * p.across + column : -1
    return g && i < g.count ? g.first + i : -1
}
function range(p, from, to) {             // the first and the last whose row touches this strip
    let first = p.count, last = -1
    for (const g of p.groups) {
        if (g.end <= from || g.y >= to || !g.count) continue
        first = Math.min(first, g.first + Math.max(0, Math.floor((from - g.y) / p.cell)) * p.across)
        last = Math.max(last, g.first + Math.min(g.count, Math.ceil((to - g.y) / p.cell) * p.across) - 1)
    }
    return { first: first, last: last }
}
// Those that a rubber band touches. `inset`: empty space at the sides of a cell that does not count.
function inside(p, x, y, width, height, inset) {
    const all = [], from = Math.max(0, Math.ceil((x - p.side + inset) / p.pitch - 1)), to = Math.min(p.across - 1, Math.floor((x + width - p.side - inset) / p.pitch))
    for (const g of p.groups) {
        if (g.end <= y || g.y >= y + height) continue
        const low = Math.max(0, Math.floor((y - g.y) / p.cell)), high = Math.min(Math.ceil(g.count / p.across) - 1, Math.floor((y + height - g.y) / p.cell))
        for (let row = low; row <= high; ++row)
            for (let c = from; c <= to; ++c) { const i = row * p.across + c; if (i < g.count) all.push(g.first + i) }
    }
    return all
}
// Where an arrow key leads from i: dx to the side, dy up or down, there to the nearest one in the same column.
function step(p, i, dx, dy) {
    if (!p.count) return -1
    if (i < 0) return dx < 0 || dy < 0 ? p.count - 1 : 0
    if (dx) return Math.max(0, Math.min(p.count - 1, i + dx))
    const g = groupAt(p, i), n = i - g.first, column = n % p.across, row = Math.floor(n / p.across) + dy, rows = Math.ceil(g.count / p.across)
    if (row >= 0 && row < rows) return g.first + Math.min(g.count - 1, row * p.across + column)
    const other = p.groups[p.groups.indexOf(g) + dy]
    if (!other) return i
    const start = dy > 0 ? 0 : (Math.ceil(other.count / p.across) - 1) * p.across
    return other.first + Math.min(other.count - 1, start + column)
}
