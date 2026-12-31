import QtQuick
import Quickshell

// Apps: which window belongs to which, what lies in the Dock, and starting them.
Item {
    id: apps
    required property var compositor
    required property var settings
    property var badges: ({})             // id: { count, percent, urgent } (Badges.qml)
    property var starting: ({})           // id: when it was started
    property var recents: []              // ids, the last first

    // Windows are named by their class, apps by the name of their .desktop file. Not all agree.
    readonly property var others: ({ "libreoffice-startcenter": "libreoffice-startcenter", "soffice": "libreoffice-startcenter", "org.quickshell": "dynos-settings", "steam_app": "steam" })
    property var known: ({})              // name: the id of its entry. Not the entry: Quickshell throws it away when it reads them again
    function entryOf(name) {
        if (!name) return null
        void DesktopEntries.applications.values.length  // they are read after the start, and again after an install
        let entry = known[name] ? DesktopEntries.byId(known[name]) : null
        if (!entry) {
            entry = DesktopEntries.byId(others[name] || name) || DesktopEntries.heuristicLookup(others[name] || name) || null
            if (entry) known[name] = entry.id
        }
        return entry
    }
    function idOf(window) {
        const entry = entryOf(window.class)
        return entry ? entry.id : window.class || ""
    }
    function nameOf(id) {
        const entry = entryOf(id)
        return entry ? entry.name : id.replace(/^.*\./, "").replace(/^./, c => c.toUpperCase())
    }
    function iconOf(id) {
        const entry = entryOf(id)
        return Quickshell.iconPath(entry && entry.icon || id, "application-x-executable")
    }
    // Its picture has the shape of dynOS. What counts is the picture: many apps of others have one that was made for dynOS (apps.conf).
    function ours(id) { const entry = entryOf(id); return /(^|\/)(org\.dynos\.|dynos-)[^\/]*$/.test(entry && entry.icon || id) }
    function windowsOf(id) { return compositor.windows.filter(w => idOf(w) === id) }

    readonly property string active: compositor.window ? idOf(compositor.window) : "org.dynos.Vault"
    readonly property var all: [...DesktopEntries.applications.values].filter(e => !e.noDisplay).sort((a, b) => a.name.localeCompare(b.name))
    readonly property var running: {
        const ids = []
        for (const w of compositor.windows) { const id = idOf(w); if (id && !ids.includes(id)) ids.push(id) }
        return ids
    }
    onRunningChanged: {
        const still = {}
        for (const id in starting) if (!running.includes(id)) still[id] = starting[id]
        starting = still
        recents = running.filter(id => !settings.kept.pinned.includes(id)).concat(recents.filter(id => !running.includes(id) && !settings.kept.pinned.includes(id))).slice(0, 12)
    }

    function launch(id) {
        const entry = entryOf(id)
        if (!entry) return
        if (!running.includes(id)) { starting = Object.assign({}, starting, { [id]: Date.now() }); giveUp.restart() }
        run(entry.runInTerminal ? ["dynos-quantum", "-e", ...entry.command] : entry.command, entry.workingDirectory)
    }
    // Each app in a scope of its own: otherwise it belongs to dynos-desktop.service, counts against its memory and ends with it.
    function run(command, folder) {
        Quickshell.execDetached({ command: ["systemd-run", "--user", "--scope", "--quiet", "--collect", "--slice=app.slice", "--", ...command], workingDirectory: folder || "" })
    }
    Timer { id: giveUp; interval: 15000; onTriggered: apps.starting = ({}) } // some apps never open a window

    // As a click in the Dock: to the front, back from the Dock, or start it.
    function open(id) {
        const mine = windowsOf(id)
        if (!mine.length) return launch(id)
        const up = mine.filter(w => !compositor.minimized.includes(w.address))
        if (!up.length) return compositor.raise(mine[0].address)
        for (const w of up.slice().reverse()) compositor.raise(w.address) // all of them, the last used on top
    }
    // ⌘`: the other windows of this app, in the order they were opened.
    function nextWindow(way) {
        const mine = windowsOf(active).filter(w => !compositor.minimized.includes(w.address)).map(w => w.address).sort()
        return mine[(mine.indexOf(compositor.active) + way + mine.length) % mine.length] || ""
    }
    function hide(id) { for (const w of windowsOf(id)) if (!compositor.minimized.includes(w.address)) compositor.tell("minimize " + w.address) }
    function quit(id) { for (const w of windowsOf(id)) compositor.close(w.address) }

    readonly property var dock: {
        const line = n => ({ id: "line" + n, kind: "line" })
        const app = id => {
            const said = badges[id.toLowerCase()] || { count: 0, percent: -1 }
            return { id: id, kind: "app", name: nameOf(id), source: iconOf(id), plate: !ours(id), running: running.includes(id), starting: starting[id] !== undefined, progress: said.percent / 100, badge: said.count > 999 ? "999+" : said.count ? String(said.count) : "" }
        }
        const pinned = settings.kept.pinned.filter(id => entryOf(id)), extra = running.filter(id => !pinned.includes(id)).reverse()
        const late = settings.kept.dockRecents ? recents.filter(id => !running.includes(id) && !pinned.includes(id) && entryOf(id)).slice(0, 3) : []
        const away = compositor.windows.filter(w => compositor.minimized.includes(w.address))
        const grid = { id: "apps", kind: "app", name: "Apps", source: Qt.resolvedUrl("../look/apps.svg"), plate: false, running: false, starting: false, progress: -1, badge: "" }
        const first = pinned.map(app)
        first.splice(1, 0, grid)          // beside the files, as on a Mac
        return first.concat(extra.length + late.length ? [line(1)] : [], extra.map(app), late.map(app), [line(2)],
            away.map(w => ({ id: w.address, kind: "window", name: w.title, source: iconOf(idOf(w)), plate: !ours(idOf(w)), progress: -1, badge: "" })),
            [{ id: "downloads", kind: "stack", name: "Downloads", source: Quickshell.iconPath("folder-download"), plate: false, progress: -1, badge: "" },
             { id: "trash", kind: "trash", name: "Trash", source: Quickshell.iconPath("user-trash"), plate: false, progress: -1, badge: "" }])
    }
}
