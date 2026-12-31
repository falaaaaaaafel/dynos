.pragma library
.import "glyphs.js" as Glyphs
.import "Corner.js" as Corner

// The pictures of files and folders, drawn here: a card folder with a thumb notch, and a sheet with the sign of its kind.
// They have the corner of Corner.js and the light of the app icons (/usr/local/lib/dynos/shape-icon), and folders the accent
// colour. They are texts of SVG, so Image keeps each of them once, however many files look like that.

const SIGNS = { document: "file-text", pdf: "file-text", table: "file-spreadsheet", slides: "gallery-thumbnails", image: "image", video: "film", sound: "music", text: "list",
    code: "code", archive: "archive", font: "type", disk: "hard-drive", app: "layout-grid", other: "file" }
const INKS = { document: "#4a6fa5", pdf: "#d93a3a", table: "#2b8a5c", slides: "#cf6a2a", image: "#2f86d6", video: "#40566e", sound: "#c8405e", text: "#6b7280", code: "#0f7683",
    archive: "#927235", font: "#4b5563", disk: "#6b7280", app: "#0a78e8", other: "#80858f" }
const OWN = { code: "<path d='m16 18 6-6-6-6M8 6l-6 6 6 6'/>" }
const PLACES = { Desktop: "monitor", Documents: "file-text", Downloads: "download", Pictures: "image", Music: "music", Videos: "film", Movies: "film", Templates: "copy", Public: "share" }

function url(body) { return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 128 128'>" + body.replace(/#/g, "%23") + "</svg>" }
function sign(name, ink, line, x, y, size) {
    return "<g transform='translate(" + x + " " + y + ") scale(" + size / 24 + ")' fill='none' stroke='" + ink + "' stroke-width='" + line + "' stroke-linecap='round' stroke-linejoin='round'>" + (OWN[name] || Glyphs.SHAPES[name] || "") + "</g>"
}

// A line through these points [x, y, length of the corner] and back to the first. Its corners are those of Corner.js: one
// Bézier curve that starts with the side, ends with the other one and has its middle where |x|^n + |y|^n = 1 has it.
const LEAN = (8 * Math.pow(2, -1 / Corner.POWER) - 4) / 3
function bent(points) {
    const n = points.length, to = (a, b, by) => { const far = Math.hypot(b[0] - a[0], b[1] - a[1]) || 1; return (a[0] + (b[0] - a[0]) / far * by).toFixed(2) + " " + (a[1] + (b[1] - a[1]) / far * by).toFixed(2) }
    return points.map((p, i) => { const from = points[(i + n - 1) % n], on = points[(i + 1) % n], r = p[2]; return (i ? "L" : "M") + to(p, from, r) + "C" + to(p, from, r * (1 - LEAN)) + " " + to(p, on, r * (1 - LEAN)) + " " + to(p, on, r) }).join("") + "z"
}
function mix(colour, other, share) {      // colours as #rrggbb; the desktop may give #aarrggbb
    const part = (text, at) => parseInt(String(text).slice(-6).slice(at, at + 2), 16)
    return "#" + [0, 2, 4].map(at => Math.round(part(colour, at) * (1 - share) + part(other, at) * share).toString(16).padStart(2, "0")).join("")
}
function shade(name, from, to, colours) { return "<linearGradient id='" + name + "' x1='0' y1='" + from + "' x2='0' y2='" + to + "' gradientUnits='userSpaceOnUse'>" + colours.map((c, i) => "<stop offset='" + (c[2] === undefined ? i / (colours.length - 1) : c[2]) + "' stop-color='" + c[0] + "' stop-opacity='" + c[1] + "'/>").join("") + "</linearGradient>" }

const ACCENT = "#0a84ff"
const WHITE = "#ffffff", BLACK = "#000000"
// The card at the back with its tab, the sheet in it, and the front with room for a thumb. `by`: that much further inside.
const back = by => bent([[7 + by, 20 + by, 13], [47 - by / 2, 20 + by, 9], [57 - by / 2, 30 + by, 9], [121 - by, 30 + by, 17], [121 - by, 108 - by, 22], [7 + by, 108 - by, 22]])
const front = by => bent([[7 + by, 45 + by, 15], [51 - by, 45 + by, 5], [54.5 - by, 55 + by, 8], [73.5 + by, 55 + by, 8], [77 + by, 45 + by, 5], [121 - by, 45 + by, 15], [121 - by, 108 - by, 22 - by], [7 + by, 108 - by, 22 - by]])
const BACK = back(0), FRONT = front(0), RIM = front(0.7), SHEET = bent([[14, 36, 9], [114, 36, 9], [114, 80, 5], [14, 80, 5]])
// A sheet with its corner turned down, one without, and a disk: its case and the lid of it.
const PAGE = bent([[22, 8, 14], [75, 8, 3], [106, 39, 3], [106, 120, 14], [22, 120, 14]]), FOLD = bent([[75, 8, 3], [106, 39, 3], [75, 39, 13]]), LEAF = bent([[22, 8, 14], [106, 8, 14], [106, 118, 14], [22, 118, 14]])
const CASE = bent([[22.5, 22, 13], [105.5, 22, 13], [119, 80, 3], [119, 106, 14], [9, 106, 14], [9, 80, 3]]), LID = bent([[22.5, 22, 13], [105.5, 22, 13], [118.5, 80, 0], [9.5, 80, 0]])

// `accent`: the colour of the user. The sign is a dark tone of it, which is seen on every one of them; white is not on yellow.
function folder(name, home, dark, accent) {
    const mark = home ? "house" : PLACES[name], main = accent || ACCENT, tone = (light, deep) => mix(mix(main, WHITE, light), BLACK, deep)
    return url("<defs>" + shade("a", 45, 108, dark ? [[tone(0.4, 0.03), 1], [tone(0.2, 0.08), 1]] : [[tone(0.54, 0), 1], [tone(0.3, 0.03), 1]])
        + shade("b", 45, 108, [[WHITE, 0.55], [WHITE, 0.08, 0.4], [WHITE, 0.22]]) + "</defs>"
        + "<path d='" + BACK + "' fill='" + (dark ? tone(0.12, 0.2) : tone(0.2, 0.13)) + "'/>"
        + "<path d='" + SHEET + "' fill='#fff' fill-opacity='.9'/>"
        + "<path d='" + FRONT + "' fill='url(#a)'/><path d='" + RIM + "' fill='none' stroke='url(#b)' stroke-width='1.4'/>"
        + (mark ? sign(mark, tone(0, 0.4), 2.2, 45, 62, 38) : ""))
}
function sheet(group, ending, small, dark) {
    const ink = INKS[group] || INKS.other, paper = dark ? ["#f2f2f4", "#dcdce0"] : ["#ffffff", "#f1f2f5"], word = small || ending.length > 5 ? "" : ending.toUpperCase()
    return url("<defs><linearGradient id='a' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + paper[0] + "'/><stop offset='1' stop-color='" + paper[1] + "'/></linearGradient></defs>"
        + "<path d='" + PAGE + "' fill='url(#a)' stroke='#000' stroke-opacity='.2' stroke-width='" + (small ? 4 : 1.5) + "'/>"
        + "<path d='" + FOLD + "' fill='#000' fill-opacity='.13'/>"
        + (word ? sign(SIGNS[group] || "file", ink, 1.900, 42, 42, 44) + "<text x='64' y='109' font-family='Inter' font-size='15' font-weight='700' text-anchor='middle' fill='" + ink + "'>" + word.replace(/[^A-Z0-9]/g, "") + "</text>"
                : sign(SIGNS[group] || "file", ink, small ? 2.600 : 1.900, small ? 32 : 38, small ? 45 : 50, small ? 64 : 52)))
}
// A disk in its case, seen from the front and a little from above. `kind`: usb, card, disc or disk.
const ON_DISKS = { usb: "usb", card: "sd-card", disc: "circle-dot" }
function disk(kind, dark) {
    const top = dark ? ["#c9ccd3", "#a3a7b0"] : ["#f7f8fa", "#d9dce2"], front = dark ? ["#8b8f99", "#70747e"] : ["#c3c7cf", "#a4a9b3"]
    return url("<defs><linearGradient id='a' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + top[0] + "'/><stop offset='1' stop-color='" + top[1] + "'/></linearGradient>"
        + "<linearGradient id='b' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + front[0] + "'/><stop offset='1' stop-color='" + front[1] + "'/></linearGradient></defs>"
        + "<path d='" + CASE + "' fill='url(#b)' stroke='#000' stroke-opacity='.22' stroke-width='1.500'/>"
        + "<path d='" + LID + "' fill='url(#a)'/>"
        + "<path d='M9.500 80.500h109' stroke='#fff' stroke-opacity='.6' stroke-width='1.500'/>"
        + "<circle cx='105' cy='93' r='3' fill='#34c759'/>"
        + (ON_DISKS[kind] ? "<g transform='translate(0 8) scale(1 .86)'>" + sign(ON_DISKS[kind], dark ? "#4b4f58" : "#767b86", 1.900, 45, 27, 38) + "</g>" : ""))
}
function of(entry, size, home, dark, accent) {
    if (entry.disk) return disk(entry.disk, dark)
    if (entry.folder) return folder(size < 28 ? "" : entry.name, size >= 28 && entry.path === home, dark, accent)
    const dot = entry.name.lastIndexOf(".")
    return sheet(entry.group, dot > 0 ? entry.name.slice(dot + 1) : "", size < 40, dark)
}
// What hangs from the pointer while files are carried: the first of them, sheets behind it, and how many they are.
function pile(entries, dark, accent) {
    const first = of(entries[0], 64, "", dark, accent)
    if (entries.length === 1) return first
    const back = turn => "<path transform='rotate(" + turn + " 64 63)' d='" + LEAF + "' fill='" + (dark ? "#d2d2d8" : "#f4f4f7") + "' stroke='#000' stroke-opacity='.22' stroke-width='1.500'/>"
    return url((entries.length > 2 ? back(9) : "") + back(-7) + first.slice(first.indexOf("'>") + 2, -6)
        + "<circle cx='104' cy='24' r='20' fill='#ff3b30'/><text x='104' y='32' font-family='Inter' font-size='" + (entries.length > 99 ? 17 : 22) + "' font-weight='700' text-anchor='middle' fill='#fff'>" + entries.length + "</text>")
}
