.pragma library

// The files that lie on the desktop: a grid that begins at the top right, as on a Mac, and what moves in it.
// A place is { c, r }: columns from the right, rows from the top. So it stays where it is when the screen gets another size.
const WIDE = 104                          // of a cell
const HIGH = 112
const ICON = 64

// area: { x, y, w, h } of the screen that neither the island nor the Dock needs.
function gridOf(area) { return { x: area.x, y: area.y, w: area.w, columns: Math.max(1, Math.floor(area.w / WIDE)), rows: Math.max(1, Math.floor(area.h / HIGH)) } }
function at(grid, place) { return { x: grid.x + grid.w - (place.c + 1) * WIDE, y: grid.y + place.r * HIGH } }
function cellAt(grid, x, y) {             // of a corner of a cell, wherever it was let go of
    const within = (v, most) => Math.max(0, Math.min(most - 1, Math.round(v)))
    return { c: within((grid.x + grid.w - x) / WIDE - 1, grid.columns), r: within((y - grid.y) / HIGH, grid.rows) }
}
function key(p) { return p.c + " " + p.r }
function free(grid, taken, near) {        // the nearest free cell; without `near` the first one, column by column
    let best = null, least = Infinity
    for (let c = 0; c < grid.columns; ++c) for (let r = 0; r < grid.rows; ++r) {
        if (taken[c + " " + r]) continue
        if (!near) return { c: c, r: r }
        const far = Math.pow((c - near.c) * WIDE, 2) + Math.pow((r - near.r) * HIGH, 2)
        if (far < least) { least = far; best = { c: c, r: r } }
    }
    return best || { c: grid.columns - 1, r: grid.rows - 1 } // full: the last cell takes them all
}

// Where each file lies. `kept`: { name: { c, r } } from the last time. With `sorted` the order alone decides.
function arrange(names, kept, grid, sorted) {
    const places = {}, taken = {}, later = []
    const put = (name, p) => { places[name] = p; taken[key(p)] = true }
    for (const name of names) {
        const p = kept[name]
        if (!sorted && p && p.c < grid.columns && p.r < grid.rows && !taken[key(p)]) put(name, { c: p.c, r: p.r }); else later.push(name)
    }
    for (const name of later) put(name, free(grid, taken, !sorted && kept[name] || null))
    return places
}
// Some of them were carried by (dx, dy) pixels. They keep their pattern, and nobody has to make way for them.
function carry(names, places, grid, dx, dy) {
    const next = {}, taken = {}
    for (const name in places) if (!names.includes(name)) { next[name] = places[name]; taken[key(places[name])] = true }
    const goals = names.filter(n => places[n]).map(n => { const p = at(grid, places[n]); return { name: n, place: cellAt(grid, p.x + dx, p.y + dy) } })
    for (const g of goals) { const p = taken[key(g.place)] ? free(grid, taken, g.place) : g.place; next[g.name] = p; taken[key(p)] = true }
    return next
}
// The next one for an arrow key: near, and rather ahead than beside.
function next(places, from, dx, dy) {
    if (!places[from]) { let first = ""; for (const n in places) if (!first || places[n].c < places[first].c || places[n].c === places[first].c && places[n].r < places[first].r) first = n; return first }
    let best = from, least = Infinity
    for (const name in places) {
        const x = -(places[name].c - places[from].c) * WIDE, y = (places[name].r - places[from].r) * HIGH, ahead = x * dx + y * dy, beside = Math.abs(x * dy) + Math.abs(y * dx)
        if (name !== from && ahead > 0 && ahead + 2 * beside < least) { least = ahead + 2 * beside; best = name }
    }
    return best
}
// Which ones a frame touches that is drawn with the pointer: their picture or their name, not the air around.
function touched(places, grid, box) {
    return Object.keys(places).filter(n => { const p = at(grid, places[n]); return p.x + 20 < box.x + box.w && p.x + WIDE - 20 > box.x && p.y + 4 < box.y + box.h && p.y + HIGH - 16 > box.y })
}
function unused(names, wanted) {          // "New Folder", "New Folder 2", ...
    const have = names.map(n => n.toLowerCase())
    for (let i = 1; ; ++i) { const n = i > 1 ? wanted + " " + i : wanted; if (!have.includes(n.toLowerCase())) return n }
}
// A disk lies among the files. No file can be called "/…", so that is how the names of disks begin here.
function nameOfDisk(label, taken) {
    const name = "/" + label.replace(/\//g, ":")
    for (let i = 1; ; ++i) { const n = i > 1 ? name + "/" + i : name; if (!taken.includes(n)) return n }
}
function isDisk(name) { return name.startsWith("/") && !name.startsWith("//") } // two of them: a pile (Piles.js)
function shownAs(name) { return isDisk(name) ? name.split("/")[1] : name }
function wrongName(name) { return !name || name === "." || name === ".." || name.includes("/") || name.length > 255 }
// How much of a name is chosen when it is to be changed: all but the ending.
function stem(name, folder) { const dot = name.lastIndexOf("."); return folder || dot < 1 ? name.length : dot }

// Letters on a wallpaper. `lights` is the light (relative luminance, 0..1) of every spot below them. What the eye tells
// apart is the ratio (l + 0.05) / (m + 0.05), so dark letters are the better ones when the middle of ln(l + 0.05) is above
// that of black and white. A bright line below light letters is veiled: `veil` is how much black (or white) has to cover
// the worst spot until the ratio there is READABLE.
const READABLE = 4.5, INK = 0.0052
function shade(light) { return light <= 0.0031308 ? 12.92 * light : 1.055 * Math.pow(light, 1 / 2.4) - 0.055 }
function letters(lights) {
    let sum = 0, least = 1, most = 0
    for (const l of lights) { sum += Math.log(l + 0.05); least = Math.min(least, l); most = Math.max(most, l) }
    const dark = lights.length > 0 && sum / lights.length > Math.log(0.05 * 1.05) / 2
    const goal = shade(dark ? (INK + 0.05) * READABLE - 0.05 : 1.05 / READABLE - 0.05), worst = shade(dark ? least : most)
    return { dark, veil: lights.length ? Math.max(0, dark ? (goal - worst) / (1 - worst) : 1 - goal / worst) || 0 : 0 }
}
