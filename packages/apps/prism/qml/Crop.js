.pragma library

// What is taken of a picture. All in pixels of the picture as it is; `c` is { x, y, w, h, angle, free, q }.
// angle: how the picture lies, in degrees, clockwise; the box turns the other way in it. q: four corners of their own.
function corners(c) {
    if (c.free) return c.q
    const a = c.angle * Math.PI / 180, mx = c.x + c.w / 2, my = c.y + c.h / 2, turn = (x, y) => ({ x: mx + x * Math.cos(a) - y * Math.sin(a), y: my + x * Math.sin(a) + y * Math.cos(a) })
    return [turn(-c.w / 2, -c.h / 2), turn(c.w / 2, -c.h / 2), turn(c.w / 2, c.h / 2), turn(-c.w / 2, c.h / 2)]
}
function fits(c, W, H) { return corners(c).every(p => p.x >= -0.01 && p.y >= -0.01 && p.x <= W + 0.01 && p.y <= H + 0.01) }
// The largest part of a change that keeps the box inside: halves the way 20 times.
function kept(was, now, W, H) {
    if (fits(now, W, H)) return now
    if (!fits(was, W, H)) return shrunk(now, W, H)
    let a = 0, b = 1
    const mix = t => Object.assign({}, now, { x: was.x + (now.x - was.x) * t, y: was.y + (now.y - was.y) * t, w: was.w + (now.w - was.w) * t, h: was.h + (now.h - was.h) * t })
    for (let i = 0; i < 20; ++i) { const m = (a + b) / 2; if (fits(mix(m), W, H)) a = m; else b = m }
    return mix(a)
}
function shrunk(c, W, H) {                // about its middle, until its corners are on the picture
    const mx = Math.max(1, Math.min(W - 1, c.x + c.w / 2)), my = Math.max(1, Math.min(H - 1, c.y + c.h / 2))
    let a = 0, b = 1
    const of = t => Object.assign({}, c, { x: mx - c.w * t / 2, y: my - c.h * t / 2, w: c.w * t, h: c.h * t })
    if (fits(of(1), W, H)) return of(1)
    for (let i = 0; i < 24; ++i) { const m = (a + b) / 2; if (fits(of(m), W, H)) a = m; else b = m }
    return of(a)
}
function whole(W, H) { return { x: 0, y: 0, w: W, h: H, angle: 0, ratio: 0, free: false, q: [{ x: 0, y: 0 }, { x: W, y: 0 }, { x: W, y: H }, { x: 0, y: H }] } }
function shaped(c, ratio, W, H) {         // the largest box of this shape about the same middle
    if (!ratio) return Object.assign({}, c, { ratio: 0 })
    const r = c.h > c.w && ratio !== 1 && !c.lies ? 1 / ratio : ratio, w = Math.min(W, H * r)
    return shrunk(Object.assign({}, c, { ratio: r, w: w, h: w / r, x: c.x + c.w / 2 - w / 2, y: c.y + c.h / 2 - w / r / 2 }), W, H)
}
function straightened(c, angle, W, H) {   // it stays as large as it can be, up to what it was
    const full = c.full && c.full.ratio === c.ratio ? c.full : { w: c.w, h: c.h, ratio: c.ratio }
    const mx = c.x + c.w / 2, my = c.y + c.h / 2
    return Object.assign(shrunk(Object.assign({}, c, { angle: angle, w: full.w, h: full.h, x: mx - full.w / 2, y: my - full.h / 2 }), W, H), { full: full })
}
// Pulled at handle i (0..7 clockwise from the upper left; -1: moved) by dx, dy in the box's own directions.
function pulled(c, i, dx, dy, W, H, even) {
    if (i < 0) { const a = c.angle * Math.PI / 180; return kept(c, Object.assign({}, c, { x: c.x + dx * Math.cos(a) - dy * Math.sin(a), y: c.y + dx * Math.sin(a) + dy * Math.cos(a) }), W, H) }
    const left = i === 0 || i >= 6, right = i >= 2 && i <= 4, top = i <= 2, bottom = i >= 4 && i <= 6, r = c.ratio || (even ? c.w / c.h : 0)
    let w = Math.max(8, c.w + (left ? -dx : right ? dx : 0)), h = Math.max(8, c.h + (top ? -dy : bottom ? dy : 0))
    if (r) { if ((left || right) && (top || bottom)) { if (w / r > h) h = w / r; else w = h * r } else if (left || right) h = w / r; else w = h * r }
    // The side across from the hand stays where it is; that is in the box's directions, so its middle moves turned.
    const ox = left ? (c.w - w) / 2 : right ? (w - c.w) / 2 : 0, oy = top ? (c.h - h) / 2 : bottom ? (h - c.h) / 2 : 0, a = c.angle * Math.PI / 180
    const mx = c.x + c.w / 2 + ox * Math.cos(a) - oy * Math.sin(a), my = c.y + c.h / 2 + ox * Math.sin(a) + oy * Math.cos(a)
    return kept(c, Object.assign({}, c, { x: mx - w / 2, y: my - h / 2, w: w, h: h, full: undefined }), W, H)
}
