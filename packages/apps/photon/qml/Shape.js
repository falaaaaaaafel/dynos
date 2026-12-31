.pragma library

// How large a window is for a film. `natural`: the picture in pixels of the film, `room`: the screen in pixels of the
// desktop, `dots`: pixels of the screen for each of those. A window always keeps the shape of the picture.
const LEAST = Qt.size(340, 192)

function open(natural, room, dots) {      // as large as the film, but it leaves a part of the desktop free
    return inside(natural, dots, room.width * 0.8, room.height * 0.8)
}
function actual(natural, room, dots, times) { return inside(natural, dots / times, room.width, room.height) }
function fit(natural, room) { return inside(natural, 1e-6, room.width, room.height) }
function grown(natural, now, room, by) {
    const area = Math.sqrt(now.width * now.height * by * by), ratio = natural.width / natural.height
    return inside(natural, natural.width / (area * Math.sqrt(ratio)), room.width, room.height)
}
function inside(natural, dots, wide, high) {
    if (!(natural.width > 0) || !(natural.height > 0)) return LEAST
    const most = Math.min(1 / dots, wide / natural.width, high / natural.height)
    const least = Math.max(LEAST.width / natural.width, LEAST.height / natural.height) // so that its controls have room
    const scale = Math.min(Math.max(most, least), Math.max(wide / natural.width, high / natural.height))
    return Qt.size(Math.round(Math.min(wide, natural.width * scale)), Math.round(Math.min(high, natural.height * scale)))
}
// Where the picture is in a view that keeps its shape; `fill`: it covers the view, and its edges are cut off.
function place(natural, wide, high, fill) {
    if (!(natural.width > 0) || !(natural.height > 0) || wide <= 0 || high <= 0) return Qt.rect(0, 0, wide, high)
    const scale = fill ? Math.max(wide / natural.width, high / natural.height) : Math.min(wide / natural.width, high / natural.height)
    const w = natural.width * scale, h = natural.height * scale
    return Qt.rect((wide - w) / 2, (high - h) / 2, w, h)
}
// A place on the screens where a small window does not lie in what is filmed; null if there is none. `target`: {x, y, wide,
// high} of all that is filmed, `screens`: the same for each screen.
function aside(target, screens, wide, high) {
    const gap = 16
    for (const s of screens) {
        const x = Math.max(s.x + gap, Math.min(s.x + s.wide - wide - gap, target.x + (target.wide - wide) / 2)), y = Math.max(s.y + 48, Math.min(s.y + s.high - high - gap, target.y))
        const spots = [[x, target.y + target.high + gap], [x, target.y - high - gap], [target.x + target.wide + gap, y], [target.x - wide - gap, y], [s.x + (s.wide - wide) / 2, s.y + s.high - high - 90]]
        for (const p of spots) {
            const inside = p[0] >= s.x && p[1] >= s.y && p[0] + wide <= s.x + s.wide && p[1] + high <= s.y + s.high
            const apart = p[0] >= target.x + target.wide || p[0] + wide <= target.x || p[1] >= target.y + target.high || p[1] + high <= target.y
            if (inside && apart) return Qt.point(Math.round(p[0]), Math.round(p[1]))
        }
    }
    return null
}
