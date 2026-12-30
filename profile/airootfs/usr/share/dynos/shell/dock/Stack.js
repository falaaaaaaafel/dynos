.pragma library

// A folder in the Dock, opened above it: which files, in which order, and where each of them comes to rest.

// ---- the fan ----------------------------------------------------------------------------
// A blade that is held at its lower end and bent by the same moment everywhere has the same curvature everywhere
// (Euler: 1/R = M/EI). So the fan is an arc of a circle, and each file on it is turned by the angle of the arc there.
const RADIUS = 1650
const ICON = 46
const FIRST = 46                          // from the Dock's icon to the centre of the first file
const STEP = 56
const MOST = 10                           // more than that nobody finds anything in a fan

// Where a thing is that has gone `far` along the blade. lean: 1 to the right, -1 to the left. y goes up.
function along(far, lean) {
    const angle = far / RADIUS
    return { x: lean * RADIUS * (1 - Math.cos(angle)), y: RADIUS * Math.sin(angle), turn: lean * angle * 180 / Math.PI }
}
function fits(high) { return Math.max(1, Math.min(MOST, Math.floor((high - FIRST - ICON / 2) / STEP))) } // files, below the row that opens the folder

// ---- the grid -----------------------------------------------------------------------------
const CELL = 108
// As wide as it is high, in the proportion of the screen, and never wider than there are files.
function columns(count, wide, high) { return Math.max(3, Math.min(count, Math.floor(wide / CELL), Math.max(4, Math.round(Math.sqrt(count * wide / Math.max(1, high)))))) }

function viewOf(wanted, count, upright, high) {
    if (upright && wanted !== "list") return "grid" // a fan stands on the Dock
    return wanted === "fan" || wanted === "grid" || wanted === "list" ? wanted : count <= fits(high) ? "fan" : "grid"
}

// ---- the files -----------------------------------------------------------------------------
const GROUPS = {
    document: "doc docx odt rtf pages wpd", pdf: "pdf ps eps", table: "xls xlsx ods csv tsv numbers", slides: "ppt pptx odp key",
    image: "png jpg jpeg gif webp avif heic heif bmp tif tiff svg ico raw dng cr2 nef arw psd xcf", video: "mp4 mkv mov webm avi m4v wmv flv mpg mpeg 3gp ogv", sound: "mp3 flac wav ogg opus m4a aac aiff wma mid",
    text: "txt md log nfo tex", code: "js ts py c h cpp hpp rs go java kt sh zsh html css json xml yaml yml toml lua qml sql php rb", archive: "zip 7z rar tar gz tgz bz2 xz zst deb rpm",
    font: "ttf otf woff woff2 ttc", disk: "iso img dmg qcow2 vmdk", app: "exe msi apk ipa appimage pkg flatpakref desktop"
}
const GROUP_OF = {}
for (const group in GROUPS) for (const one of GROUPS[group].split(" ")) GROUP_OF[one] = group
const SHOWN_ITSELF = ["png", "jpg", "jpeg", "gif", "webp", "avif", "bmp", "svg"] // Qt draws these without help

function endingOf(name) { const dot = name.lastIndexOf("."); return dot > 0 ? name.slice(dot + 1).toLowerCase() : "" }
function unfinished(name) { return /\.(part|partial|crdownload|download)$/i.test(name) } // a browser is still writing it
function fileOf(name, url, path, folder, time) {
    const ending = endingOf(name)
    return { name: name, url: String(url), path: path, folder: folder, time: time, group: folder ? "folder" : GROUP_OF[ending] || "other", picture: !folder && SHOWN_ITSELF.includes(ending) ? String(url) : "" }
}
function sorted(files, by) {
    const name = (a, b) => a.name.localeCompare(b.name)
    const order = { name: name, kind: (a, b) => a.group.localeCompare(b.group) || endingOf(a.name).localeCompare(endingOf(b.name)) || name(a, b), added: (a, b) => b.time - a.time || name(a, b) }
    return files.filter(f => !unfinished(f.name)).sort(order[by] || order.added)
}

// What `gio mime` says of one kind of file after another ("= text/plain" before each): the apps that open all of them, those that name
// the kind itself first, and the one that does it by itself, if it is the same for all.
function openers(text) {
    const kinds = []
    let part = ""
    for (const line of String(text).split("\n")) {
        const kind = /^= (\S+)$/.exec(line), app = /^\s+(\S+)\.desktop$/.exec(line), own = /^\S.*: (\S+)\.desktop$/.exec(line)
        if (kind) { kinds.push({ kind: kind[1], standard: "", all: [], close: [] }); part = "" }
        else if (!kinds.length) continue
        else if (own) kinds[kinds.length - 1].standard = own[1]
        else if (/^Registered/.test(line)) part = "all"
        else if (/^Recommended/.test(line)) part = "close"
        else if (app && part) kinds[kinds.length - 1][part].push(app[1])
    }
    if (!kinds.length) return { kinds: [], apps: [], standard: "" }
    const every = id => kinds.every(k => k.all.includes(id) || k.close.includes(id) || k.standard === id), first = kinds[0]
    const apps = [first.standard].concat(first.close, first.all).filter((id, i, list) => id && list.indexOf(id) === i && every(id))
    return { kinds: kinds.map(k => k.kind), apps: apps.slice(0, 16), standard: kinds.every(k => k.standard === first.standard) ? first.standard : "" }
}
