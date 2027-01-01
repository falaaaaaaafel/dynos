.pragma library

// What lies where in Horizon. Everything that can be chosen is a row with a place and a size; `head` is only read.

const KINDS = [["", "All"], ["app", "Apps"], ["file", "Files"], ["folder", "Folders"], ["page", "Settings"], ["do", "Actions"], ["sign", "Emoji"], ["clip", "Clipboard"]]
const NAMES = { app: "Apps", window: "Windows", do: "Actions", page: "Settings", file: "Files", folder: "Folders", sign: "Emoji", clip: "Clipboard", web: "Elsewhere", run: "Commands" }
const SORTS = [["", "All"], ["Office", "Work"], ["Graphics", "Create"], ["Network", "Internet"], ["AudioVideo", "Media"], ["Game", "Games"], ["Development", "Develop"], ["System|Settings|Utility", "Tools"]]
function fits(app, sort) { return !sort || sort.split("|").some(s => (";" + app.kind + ";").includes(";" + s + ";")) }

const HEAD = 28, ROW = 40, ANSWER = 84

// Results below one another, each kind under its name. What was worked out comes first.
function list(answer, hits, wide) {
    const all = []
    let y = 0, last = ""
    const put = (row, high) => { all.push(Object.assign(row, { x: 0, y: y, w: wide, h: high })); y += high }
    if (answer) put(Object.assign({}, answer, { row: "answer", id: "answer", kind: "answer", sort: answer.kind }), ANSWER)
    for (const hit of hits) {
        const head = NAMES[hit.kind] || ""
        if (head !== last) put({ row: "head", title: head }, HEAD)
        last = head
        put(Object.assign({}, hit, { row: "hit" }), ROW)
    }
    return all
}

// Cells beside one another, in parts that may have a name: [[name, [cells]], …]
function board(parts, wide, cell, high) {
    const all = [], columns = Math.max(1, Math.floor(wide / cell)), w = wide / columns
    let y = 0
    for (const [name, cells] of parts) {
        if (!cells.length) continue
        if (name) { all.push({ row: "head", title: name, x: 0, y: y, w: wide, h: HEAD }); y += HEAD }
        cells.forEach((c, i) => all.push(Object.assign({}, c, { row: "cell", x: i % columns * w, y: y + Math.floor(i / columns) * high, w: w, h: high })))
        y += Math.ceil(cells.length / columns) * high
    }
    return all
}
function length(rows) { const end = rows[rows.length - 1]; return end ? end.y + end.h : 0 }

// From one to the next with the arrow keys: along the line in reading order, or to the nearest in the next line.
function next(rows, at, dx, dy) {
    const picks = rows.map((r, i) => i).filter(i => rows[i].row !== "head")
    if (!picks.length) return -1
    if (!rows[at] || rows[at].row === "head") return picks[0]
    if (dx) return picks[Math.max(0, Math.min(picks.length - 1, picks.indexOf(at) + dx))]
    const from = rows[at], lines = picks.filter(i => dy > 0 ? rows[i].y > from.y : rows[i].y < from.y)
    if (!lines.length) return at
    const y = dy > 0 ? Math.min(...lines.map(i => rows[i].y)) : Math.max(...lines.map(i => rows[i].y))
    return lines.filter(i => rows[i].y === y).reduce((a, b) => Math.abs(rows[b].x - from.x) < Math.abs(rows[a].x - from.x) ? b : a)
}
function first(rows) { return rows.findIndex(r => r.row !== "head") }

// What can be done with one of them: [word, key, how]. The first is what Return does.
function doings(hit) {
    const copy = word => [word, "⌘C", "copy"], open = word => [word, "↩", "open"]
    switch (hit ? hit.kind : "") {
    case "answer": return [open("Copy")]
    case "app": return [open(hit.on ? "Show" : "Open")]
    case "window": return [open("Show")]
    case "file": return [open("Open"), ["Show in Vault", "⌘↩", "reveal"], copy("Copy Path")]
    case "folder": return [open("Open in Vault"), ["Show in Vault", "⌘↩", "reveal"], copy("Copy Path")]
    case "page": return [open("Open Settings")]
    case "sign": return [open("Type It"), copy("Copy")]
    case "clip": return [open("Paste"), copy("Copy")]
    case "web": return hit.id.startsWith("ask:") ? [open("Ask")] : [open("Open"), copy("Copy Link")]
    case "run": return [open("Run"), ["Run in Quantum", "⌘↩", "reveal"], copy("Copy")]
    case "do": return [open("Do It")]
    }
    return []
}
// What ⌘C takes of it.
function text(hit) { return hit.kind === "answer" ? hit.value : hit.path || hit.sign || (hit.id.startsWith("web:") ? hit.id.slice(4) : hit.title) }

function size(bytes) {
    const units = ["bytes", "KB", "MB", "GB", "TB"]
    let n = bytes, i = 0
    while (n >= 1000 && i < 4) { n /= 1000; i++ }
    return (i && n < 10 ? n.toFixed(1) : Math.round(n)) + " " + units[i]
}
