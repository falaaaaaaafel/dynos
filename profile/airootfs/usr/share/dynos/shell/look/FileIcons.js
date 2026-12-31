.pragma library
.import "glyphs.js" as Glyphs

// The pictures of files and folders, drawn here: a card folder with a thumb notch, and a sheet with the sign of its kind.
// They are texts of SVG, so Image keeps each of them once, however many files look like that.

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

function folder(name, home, dark) {
    const mark = home ? "house" : PLACES[name], light = dark ? ["#2f78c4", "#6fb2f2", "#4490df"] : ["#3f8edb", "#8cc6fb", "#58a6ef"]
    return url("<defs><linearGradient id='a' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + light[1] + "'/><stop offset='1' stop-color='" + light[2] + "'/></linearGradient></defs>"
        + "<path d='M8 33c0-6 4-10 10-10h27c4 0 6 1 9 4l5 5h51c6 0 10 4 10 10v50c0 6-4 10-10 10H18c-6 0-10-4-10-10z' fill='" + light[0] + "'/>"
        + "<path d='M16 38h96v30H16z' fill='#fff' fill-opacity='.9'/>"
        + "<path d='M8 56c0-6 4-10 10-10h60a11 11 0 0 0 22 0h10c6 0 10 4 10 10v41c0 6-4 10-10 10H18c-6 0-10-4-10-10z' fill='url(#a)'/>"
        + "<path d='M10 55c1-5 4-7.500 8-7.500h58.500a12.500 12.500 0 0 0 25 0H110c4 0 7 2.500 8 7.500' fill='none' stroke='#fff' stroke-opacity='.45' stroke-width='1.600'/>"
        + (mark ? sign(mark, "#fff", 2, 45, 60, 38) : ""))
}
function sheet(group, ending, small, dark) {
    const ink = INKS[group] || INKS.other, paper = dark ? ["#f2f2f4", "#dcdce0"] : ["#ffffff", "#f1f2f5"], word = small || ending.length > 5 ? "" : ending.toUpperCase()
    return url("<defs><linearGradient id='a' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + paper[0] + "'/><stop offset='1' stop-color='" + paper[1] + "'/></linearGradient></defs>"
        + "<path d='M22 18c0-6 4-10 10-10h43l31 31v71c0 6-4 10-10 10H32c-6 0-10-4-10-10z' fill='url(#a)' stroke='#000' stroke-opacity='.2' stroke-width='" + (small ? 4 : 1.5) + "'/>"
        + "<path d='M75 8l31 31H85c-6 0-10-4-10-10z' fill='#000' fill-opacity='.13'/>"
        + (word ? sign(SIGNS[group] || "file", ink, 1.900, 42, 42, 44) + "<text x='64' y='109' font-family='Inter' font-size='15' font-weight='700' text-anchor='middle' fill='" + ink + "'>" + word.replace(/[^A-Z0-9]/g, "") + "</text>"
                : sign(SIGNS[group] || "file", ink, small ? 2.600 : 1.900, small ? 32 : 38, small ? 45 : 50, small ? 64 : 52)))
}
// A disk in its case, seen from the front and a little from above. `kind`: usb, card, disc or disk.
const ON_DISKS = { usb: "usb", card: "sd-card", disc: "circle-dot" }
function disk(kind, dark) {
    const top = dark ? ["#c9ccd3", "#a3a7b0"] : ["#f7f8fa", "#d9dce2"], front = dark ? ["#8b8f99", "#70747e"] : ["#c3c7cf", "#a4a9b3"]
    return url("<defs><linearGradient id='a' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + top[0] + "'/><stop offset='1' stop-color='" + top[1] + "'/></linearGradient>"
        + "<linearGradient id='b' x1='0' y1='0' x2='0' y2='1'><stop offset='0' stop-color='" + front[0] + "'/><stop offset='1' stop-color='" + front[1] + "'/></linearGradient></defs>"
        + "<path d='M31 22h66c6 0 9 3 10.500 8.500L119 80v16c0 6-4 10-10 10H19c-6 0-10-4-10-10V80l11.500-49.500C22 25 25 22 31 22z' fill='url(#b)' stroke='#000' stroke-opacity='.22' stroke-width='1.500'/>"
        + "<path d='M31 22h66c6 0 9 3 10.500 8.500L118.500 80h-109l11-49.500C22 25 25 22 31 22z' fill='url(#a)'/>"
        + "<path d='M9.500 80.500h109' stroke='#fff' stroke-opacity='.6' stroke-width='1.500'/>"
        + "<circle cx='105' cy='93' r='3' fill='#34c759'/>"
        + (ON_DISKS[kind] ? "<g transform='translate(0 8) scale(1 .86)'>" + sign(ON_DISKS[kind], dark ? "#4b4f58" : "#767b86", 1.900, 45, 27, 38) + "</g>" : ""))
}
function of(entry, size, home, dark) {
    if (entry.disk) return disk(entry.disk, dark)
    if (entry.folder) return folder(size < 28 ? "" : entry.name, size >= 28 && entry.path === home, dark)
    const dot = entry.name.lastIndexOf(".")
    return sheet(entry.group, dot > 0 ? entry.name.slice(dot + 1) : "", size < 40, dark)
}
// What hangs from the pointer while files are carried: the first of them, sheets behind it, and how many they are.
function pile(entries, dark) {
    const first = of(entries[0], 64, "", dark)
    if (entries.length === 1) return first
    const back = turn => "<path transform='rotate(" + turn + " 64 63)' d='M22 18c0-6 4-10 10-10h64c6 0 10 4 10 10v90c0 6-4 10-10 10H32c-6 0-10-4-10-10z' fill='" + (dark ? "#d2d2d8" : "#f4f4f7") + "' stroke='#000' stroke-opacity='.22' stroke-width='1.500'/>"
    return url((entries.length > 2 ? back(9) : "") + back(-7) + first.slice(first.indexOf("'>") + 2, -6)
        + "<circle cx='104' cy='24' r='20' fill='#ff3b30'/><text x='104' y='32' font-family='Inter' font-size='" + (entries.length > 99 ? 17 : 22) + "' font-weight='700' text-anchor='middle' fill='#fff'>" + entries.length + "</text>")
}
