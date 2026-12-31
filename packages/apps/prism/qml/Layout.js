.pragma library

// Where the pages lie. `sizes` is [w, h, w, h, ...] in units, z how many pixels a unit has. Everything else is in pixels: the gaps
// stay what they are when it is zoomed.
const GAP = 14, SIDE = 20

function count(sizes) { return sizes.length / 2 }
function spreads(n, two, cover) {         // the first page and how many: a book begins with one alone
    const all = []
    for (let i = 0; i < n;) { const c = !two || (cover && i === 0) || i === n - 1 ? 1 : 2; all.push([i, c]); i += c }
    return all
}
function spreadOf(i, two, cover) { return !two ? i : cover ? Math.ceil(i / 2) : Math.floor(i / 2) }
// How large a spread is, in units; `gap` between two pages in pixels.
function extent(sizes, s) {
    let w = 0, h = 0
    for (let k = s[0]; k < s[0] + s[1]; ++k) { w += sizes[2 * k]; h = Math.max(h, sizes[2 * k + 1]) }
    return { w: w, h: h, gaps: (s[1] - 1) * 2 }
}
// The zoom at which something fits: "fit" all of it, "width" its width, "auto" all of it but never larger than `hundred`.
function fitting(sizes, list, how, width, height, hundred) {
    let w = 0, h = 0, g = 0
    for (const s of list) { const e = extent(sizes, s); w = Math.max(w, e.w); h = Math.max(h, e.h); g = Math.max(g, e.gaps) }
    if (!(w > 0 && h > 0)) return 1
    const across = Math.max(10, width - 2 * SIDE - g) / w, down = Math.max(10, height - 2 * GAP) / h
    return how === "width" ? across : how === "auto" ? Math.min(across, down, hundred) : Math.min(across, down)
}

// All of them below each other, or only the spread that is looked at, with its neighbours beside the window.
// view: { width, height, above, below } of the window; the result: x, y, w, h of each page (none: undefined), and how large it all is.
function lay(sizes, z, view, two, cover, flowing, current, zooms) {
    const n = count(sizes), list = spreads(n, two, cover), at = new Array(n), tops = []
    if (flowing) {
        let wide = 0
        for (const s of list) { const e = extent(sizes, s); wide = Math.max(wide, e.w * z + e.gaps) }
        const width = Math.max(view.width, wide + 2 * SIDE)
        let y = view.above + GAP
        for (const s of list) {
            const e = extent(sizes, s), high = e.h * z
            let x = (width - e.w * z - e.gaps) / 2
            tops.push(y)
            for (let k = s[0]; k < s[0] + s[1]; ++k) { const w = sizes[2 * k] * z, h = sizes[2 * k + 1] * z; at[k] = { x: x, y: y + (high - h) / 2, w: w, h: h, z: z }; x += w + 2 }
            y += high + GAP
        }
        const height = y - GAP + GAP + view.below, rest = view.height - height
        if (rest > 0) for (const a of at) a.y += rest / 2
        return { at: at, tops: tops, list: list, width: width, height: Math.max(view.height, height), lift: Math.max(0, rest / 2) }
    }
    const here = spreadOf(Math.max(0, Math.min(n - 1, current)), two, cover)
    let width = view.width, height = view.height
    for (let s = Math.max(0, here - 1); s <= Math.min(list.length - 1, here + 1); ++s) {
        const e = extent(sizes, list[s]), zz = s === here ? z : zooms(list[s]), w = e.w * zz + e.gaps, h = e.h * zz, room = view.height - view.above - view.below
        const wide = Math.max(view.width, w + 2 * SIDE), high = Math.max(view.height, h + 2 * GAP + view.above + view.below)
        let x = (wide - w) / 2 + (s - here) * (view.width + 40)
        if (s === here) { width = wide; height = high } else if (s > here) x += width - view.width
        for (let k = list[s][0]; k < list[s][0] + list[s][1]; ++k) {
            const pw = sizes[2 * k] * zz, ph = sizes[2 * k + 1] * zz
            at[k] = { x: x, y: h + 2 * GAP <= room ? view.above + (room - ph) / 2 : view.above + GAP + (h - ph) / 2, w: pw, h: ph, z: zz, aside: s !== here }
            x += pw + 2
        }
    }
    return { at: at, tops: [], list: list, width: width, height: height, lift: 0 }
}
// The pages that can be seen, one more on each side.
function seen(plan, top, height) {
    if (!plan.tops.length) { let a = -1, b = -1; plan.at.forEach((p, i) => { if (p) { if (a < 0) a = i; b = i } }); return [a, b] }
    const find = y => { let a = 0, b = plan.tops.length - 1; while (a < b) { const m = (a + b + 1) >> 1; if (plan.tops[m] + plan.lift <= y) a = m; else b = m - 1 } return a }
    const from = Math.max(0, find(top) - 1), to = Math.min(plan.list.length - 1, find(top + height) + 1)
    return [plan.list[from][0], plan.list[to][0] + plan.list[to][1] - 1]
}
// The page under a point, or the nearest one.
function pageAt(plan, range, x, y, near) {
    let best = -1, least = Infinity
    for (let i = Math.max(0, range[0]); i <= range[1]; ++i) {
        const p = plan.at[i]
        if (!p) continue
        const dx = Math.max(p.x - x, 0, x - p.x - p.w), dy = Math.max(p.y - y, 0, y - p.y - p.h), d = dx * dx + dy * dy
        if (d < least) { least = d; best = i }
    }
    return near || least === 0 ? best : -1
}
