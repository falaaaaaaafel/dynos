.pragma library

// What is open, as it is written down to open it again after a restart, and what of that comes back (Reopen.qml does it).
//   { session, desktop, tries: { id: how often it was started and did not stay }, apps: [{ id, files, state, windows: [place] }] }
// An app that runs twice is there twice. `files`: what it was started with. `state`: where an app of ours writes down what its
// windows hold (packages/apps/common/Desk.cpp). A place: { class, x, y, w, h on its screen, screen, desk, z: from the back to the
// front, last: 0 is the window with the keyboard, and full, away (in the Dock), pin where they are so }.
const FOLDERS = /^\/(usr|opt|bin|sbin|lib|lib64|etc|proc|sys|dev|run|app|nix|snap)(\/|$)/

// Windows that belong to a moment: a film out of a page, the terminal that drops from the top, a page that leaves no trace.
function passes(window) { return /^picture[- ]in[- ]picture$/i.test(window.title) || window.title === "Drop-down Quantum" || /^firefox/i.test(window.class) && /Private Browsing$/.test(window.title) }

// What of the words of a command are files that somebody opened with it. A path after an option belongs to the option, but not after
// one of `own`: with these the app is always started (libreoffice --writer FILE).
function filesOf(words, own) {
    return words.slice(1).filter((word, i) => !/^(-[^-]|--.)/.test(words[i]) || own.includes(words[i])).map(word => {
        if (!word.startsWith("file://")) return word
        try { return decodeURIComponent(word.slice(7)) } catch (e) { return "" }
    }).filter(word => word.startsWith("/") && word.length > 1 && !FOLDERS.test(word)).slice(0, 20)
}

// `clients`: as `hyprctl clients -j`, from the back to the front. `about`: { idOf(window): "" for one that nobody can start,
// filesOf(id, pid), stateOf(id, pid), screens: [{ id, name, x, y }], was: { address: the box of a window before it filled the screen } }
function apps(clients, about) {
    const found = {}, all = [], heard = {}
    clients.map((w, z) => ({ w: w, z: z })).filter(e => e.w.mapped && e.w.class && !passes(e.w)).sort((a, b) => parseInt(a.w.stableId, 16) - parseInt(b.w.stableId, 16)).forEach(e => {
        const w = e.w, id = about.idOf(w)
        if (!id) return
        const key = id + " " + w.pid
        if (!found[key]) {                // one program may be several apps, as LibreOffice is: its files are opened once
            all.push(found[key] = { id: id, files: heard[w.pid] ? [] : about.filesOf(id, w.pid), state: about.stateOf(id, w.pid), windows: [] })
            heard[w.pid] = true
        }
        const screen = about.screens.find(s => s.id === w.monitor) || { name: "", x: 0, y: 0 }
        const box = w.fullscreen > 0 && about.was[w.address] || [w.at[0] - screen.x, w.at[1] - screen.y, w.size[0], w.size[1]]
        const place = { class: w.class, x: box[0], y: box[1], w: box[2], h: box[3], screen: screen.name, desk: w.workspace.name, z: e.z, last: w.focusHistoryID }
        if (w.workspace.name === "special:hidden") place.away = true
        if (w.fullscreen > 1) place.full = true
        if (w.pinned) place.pin = true
        if (!w.floating) place.tiled = true
        found[key].windows.push(place)
    })
    return all
}
function last(app) { return Math.min(...app.windows.map(w => w.last)) }

// Together with those that have yet to come, or did not: what is open now counts more.
function whole(open, waiting) { return open.concat(waiting.filter(app => !open.some(o => o.id === app.id)).map(app => Object.assign({}, app, { waits: true }))) }

// What is looked at after every event: is there something to write down at all? The order in which windows were used changes
// with every click, and may wait longer.
function shape(windows, desktop) { return desktop + " " + windows.map(w => [w.address, w.at, w.size, w.workspace.name, w.fullscreen, w.pinned].join(",")).sort().join(" ") }
function order(windows) { return windows.map(w => w.address).join(" ") }

// The apps to start, the one with the keyboard first and then as they were used; `skipped`: they ended twice right after it.
function plan(kept) {
    const tries = kept.tries || {}, all = (kept.apps || []).filter(app => app && app.id && Array.isArray(app.windows) && app.windows.length && app.windows.every(sound))
    const go = all.filter(app => !(tries[app.id] >= 2)).sort((a, b) => last(a) - last(b))
    const left = {}
    for (const app of go) if (tries[app.id]) left[app.id] = tries[app.id]
    const desktop = close(go, kept.desktop > 0 ? kept.desktop : 1)
    const front = go.length ? go[0].windows.reduce((a, b) => b.last < a.last ? b : a) : null
    if (front && !front.away) front.front = true
    return { apps: go, tries: left, desktop: desktop, skipped: [...new Set(all.filter(app => !go.includes(app)).map(app => app.id))] }
}
// The compositor keeps no desktop without a window, so after a restart they count from one again: the only window on the second desktop
// would otherwise bring that back at every login, and the first would never be seen. Answers which of them `shown` is now: the first
// when nothing was on it.
function close(apps, shown) {
    const used = [...new Set([].concat(...apps.map(app => app.windows.map(w => w.desk))).filter(desk => /^\d+$/.test(desk)).map(Number))].sort((a, b) => a - b)
    for (const app of apps) app.windows = app.windows.map(w => /^\d+$/.test(w.desk) ? Object.assign({}, w, { desk: String(used.indexOf(Number(w.desk)) + 1) }) : w)
    return Math.max(used.indexOf(shown), 0) + 1
}
// Somebody asks for it before it is there: it lies above all the others and gets the keyboard.
function ahead(app) {
    const least = Math.min(...app.windows.map(w => w.away ? Infinity : w.last))
    return Object.assign({}, app, { windows: app.windows.map(w => Object.assign({}, w, { z: w.z + 100000, front: w.last === least })) })
}
function sound(p) { return p && typeof p.class === "string" && p.class !== "" && [p.x, p.y, p.w, p.h].every(Number.isFinite) && p.w > 0 && p.h > 0 && typeof p.desk === "string" }

// A place on the screens of today, `screens`: [{ name, width, height }], as reopen.lua wants it. At least the bar of a window can be
// taken hold of.
function placed(place, screens) {
    const screen = screens.find(s => s.name === place.screen) || screens[0]
    if (!screen) return place
    const w = Math.min(place.w, screen.width), h = Math.min(place.h, screen.height)
    const now = Object.assign({}, place, { w: w, h: h, x: Math.max(80 - w, Math.min(screen.width - 80, place.x)), y: Math.max(0, Math.min(screen.height - 80, place.y)), desk: /^(\d+$|special:)/.test(place.desk) ? place.desk : "name:" + place.desk })
    if (screens.length > 1) now.screen = screen.name; else delete now.screen
    return now
}

// As Lua, for reopen.lua.
function lua(value) {
    if (Array.isArray(value)) return "{ " + value.map(lua).join(", ") + " }"
    if (value && typeof value === "object") return "{ " + Object.keys(value).map(k => k + " = " + lua(value[k])).join(", ") + " }"
    if (typeof value === "number") return String(Math.round(value))
    return typeof value === "boolean" ? String(value) : '"' + String(value).replace(/[\\"]/g, "\\$&").replace(/[\n\r\0]/g, " ") + '"'
}
