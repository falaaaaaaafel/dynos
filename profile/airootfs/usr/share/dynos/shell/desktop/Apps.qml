import QtQuick
import Qt.labs.folderlistmodel
import Quickshell
import Quickshell.Io
import "../dock/Folders.js" as Folders
import "../dock/Groups.js" as Groups
import "../dock/OwnIcon.js" as OwnIcon
import "../look/FileIcons.js" as FileIcons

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
    // Every picture has the shape of dynOS: it was drawn for the app, or shape-icon made it of the app's own. One that has none (yet) gets a plate.
    function shaped(id) {
        void made
        const entry = entryOf(id), own = entry && entry.icon || id, there = name => fileOf(name) !== "" || Quickshell.iconPath(name, true) !== ""
        if (drawnHere.test(own)) return own
        const name = entry ? "dynos-app-" + entry.id.replace(/[^A-Za-z0-9._+-]/g, "_") : "", none = "dynos-app-application-x-executable"
        return name && there(name) ? name : !there(own) && there(none) ? none : ""     // `none`: it names a picture that nobody has
    }
    readonly property string icons: share + "/dynos/icons"
    function ownOf(id) { const file = OwnIcon.of(settings.kept.dockIcons, id, icons); return file && fileOf(file.slice(icons.length + 1, -4)) === file ? file : "" } // only while it is there
    function iconOf(id) {
        const own = ownOf(id)
        if (own) return urlOf(own)
        const entry = entryOf(id)
        const name = shaped(id) || entry && entry.icon || id
        return Quickshell.iconPath(Quickshell.iconPath(name, true) === "" && fileOf(name) || name, "application-x-executable")
    }
    function ours(id) { return ownOf(id) !== "" || shaped(id) !== "" }
    // The icon theme is read once: it does not know the picture of an app that was installed after the start. These folders say when they change.
    property var pictures: ["/usr/share/icons/hicolor/scalable/apps", "/usr/local/share/icons/hicolor/scalable/apps", share + "/icons/hicolor/512x512/apps"]
    readonly property var files: {
        const found = {}
        for (const folder of [packaged, renamed, homely, chosen]) for (let i = 0; i < folder.count; i++) found[folder.get(i, "fileName").replace(/\.[^.]*$/, "")] = folder.get(i, "filePath")
        return found
    }
    function fileOf(name) { return name[0] === "/" ? name : files[name] || "" }
    component Pictures: FolderListModel { showDirs: false; sortField: FolderListModel.Unsorted; nameFilters: ["*.svg", "*.png"] }
    Pictures { id: packaged; folder: apps.urlOf(apps.pictures[0]) }
    Pictures { id: renamed; folder: apps.urlOf(apps.pictures[1]) }
    Pictures { id: homely }                  // made first, below: a folder that is not there is not watched
    Pictures { id: chosen }                  // the same
    function urlOf(path) { return "file://" + path.split("/").map(encodeURIComponent).join("/") }
    readonly property var drawnHere: /(^|\/)(org\.dynos[.-]|dynos-)[^\/]*$/
    // name-apps gives the apps of the computer their pictures when they are installed. Those of this user alone, from Flathub and from
    // the web, get theirs here: when one comes or goes.
    readonly property string mine: all.filter(e => !drawnHere.test(e.icon)).map(e => e.id).join("\n")
    property string asked: ""
    property int made: 0
    function shape() { if (!shaping.running && asked !== mine) { asked = mine; shaping.running = true } }
    onMineChanged: shape()
    Process { id: shaping; command: ["/usr/local/lib/dynos/shape-icon", "--mine"]; onExited: { apps.made++; apps.shape() } }
    function windowsOf(id) { const mine = Groups.members(settings.kept.dockGroups, id); return compositor.windows.filter(w => mine.includes(idOf(w))) }
    function placeOf(id) { const group = Groups.of(settings.kept.dockGroups, id); return group && settings.kept.pinned.includes(group.id) ? group.id : id } // where it is in the Dock

    readonly property string front: compositor.window ? idOf(compositor.window) : ""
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

    property var comes: id => false       // it is on its way back after a restart (Reopen.qml), and now comes next
    function launch(id) {
        const entry = entryOf(id)
        if (!entry || comes(id)) return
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
        const away = mine.filter(w => compositor.minimized.includes(w.address)), gone = hidden[id] || []
        delete hidden[id]
        // It was hidden as a whole, and is back as a whole.
        const whole = up.length ? [] : away.filter(w => gone.includes(w.address))
        if (whole.length) return whole.reverse().forEach(w => compositor.raise(w.address))
        // None is up, or all that are up lie in front already: then one that was put away comes back, the last used first.
        if (away.length && (!up.length || up.some(w => w.address === compositor.active))) return compositor.raise(away[0].address)
        for (const w of up.slice().reverse()) compositor.raise(w.address) // all of them, the last used on top
    }
    // ⌘`: the other windows of this app, in the order they were opened.
    function nextWindow(way) {
        const mine = windowsOf(active).filter(w => !compositor.minimized.includes(w.address)).map(w => w.address).sort()
        return mine[(mine.indexOf(compositor.active) + way + mine.length) % mine.length] || ""
    }
    property var hidden: ({})             // id: the windows that went when it was hidden
    function hide(id, here) {             // here: only those on this desktop
        const up = windowsOf(id).filter(w => !compositor.minimized.includes(w.address) && (!here || !compositor.desktop || w.workspace.id === compositor.desktop.id)).map(w => w.address)
        if (up.length) hidden[id] = up
        for (const address of up) compositor.tell("minimize " + address)
    }
    function hideOthers(id) { for (const other of running) if (other !== id) hide(other) }
    function quit(id) { for (const w of windowsOf(id)) compositor.close(w.address) }
    function end(id) { for (const w of windowsOf(id)) compositor.kill(w.address) } // at once, what was not saved is lost

    // What lies in the Trash: its picture shows whether there is anything. A folder that is not there yet cannot be watched.
    readonly property string share: Quickshell.env("XDG_DATA_HOME") || Quickshell.env("HOME") + "/.local/share"
    readonly property string bin: share + "/Trash"
    FolderListModel { id: trash; showHidden: true; sortField: FolderListModel.Unsorted }
    Process { command: ["mkdir", "-p", "-m", "700", apps.bin, apps.bin + "/files", apps.bin + "/info", apps.pictures[2], apps.icons]; running: true; onExited: { trash.folder = apps.urlOf(apps.bin + "/files"); chosen.folder = apps.urlOf(apps.icons); homely.folder = apps.urlOf(apps.pictures[2]) } }

    readonly property var dock: {
        const line = n => ({ id: "line" + n, kind: "line" }), count = {}
        for (const w of compositor.windows) { const id = idOf(w); count[id] = (count[id] || 0) + 1 }
        const calls = new Set(compositor.windows.filter(w => (compositor.urgent || []).includes(w.address)).map(idOf))
        const app = id => {
            const said = badges[id.toLowerCase()] || { count: 0, percent: -1 }
            return { id: id, kind: "app", name: nameOf(id), source: iconOf(id), plate: !ours(id), running: running.includes(id), windows: count[id] || 0, front: id === front, urgent: !!said.urgent || calls.has(id), starting: starting[id] !== undefined, progress: said.percent / 100, badge: said.count > 999 ? "999+" : said.count ? String(said.count) : "" }
        }
        const groups = Groups.clean(settings.kept.dockGroups), members = id => (groups.find(g => g.id === id) || { apps: [] }).apps.filter(a => entryOf(a) || running.includes(a))
        const group = id => {
            const all = members(id).map(app), calling = all.some(a => a.urgent), calls_ = all.reduce((n, a) => n + (parseInt(a.badge, 10) || 0), 0)
            return { id: id, kind: "app", group: true, name: Groups.nameOf(all.map(a => a.name)), source: "", plate: true, parts: all.slice(0, Groups.SHOWN).map(a => ({ source: a.source, plate: a.plate })), running: all.some(a => a.running),
                windows: all.reduce((n, a) => n + a.windows, 0), front: all.some(a => a.front), urgent: calling, starting: false, progress: -1, badge: calls_ > 999 ? "999+" : calls_ ? String(calls_) : "" }
        }
        const pinned = settings.kept.pinned.filter(id => Groups.is(id) ? members(id).length : entryOf(id)), shown = pinned.concat(...pinned.filter(Groups.is).map(members)), extra = running.filter(id => !shown.includes(id)).reverse()
        const late = settings.kept.dockRecents ? recents.filter(id => !running.includes(id) && !shown.includes(id) && entryOf(id)).slice(0, 3) : []
        const away = settings.kept.minimizeIntoApp ? [] : compositor.windows.filter(w => compositor.minimized.includes(w.address))
        const grid = { id: "apps", kind: "app", name: "Horizon", source: Qt.resolvedUrl("../look/horizon.png"), plate: false, always: true, running: false, starting: false, progress: -1, badge: "" }
        const first = pinned.map(id => Groups.is(id) ? group(id) : app(id))
        first.splice(1, 0, grid)          // beside the files, as on a Mac
        return first.concat(extra.length + late.length ? [line(1)] : [], extra.map(app), late.map(app), [line(2)],
            away.map(w => ({ id: w.address, kind: "window", name: w.title, source: iconOf(idOf(w)), plate: !ours(idOf(w)), progress: -1, badge: "" })),
            Folders.clean(settings.kept.dockFolders).map(f => ({ id: Folders.idOf(f.path), kind: "stack", own: true, name: Folders.nameOf(f.path, settings.home), source: FileIcons.of({ folder: true, name: Folders.nameOf(f.path, settings.home), path: f.path }, 64, settings.home, settings.dark === true, String(settings.kept.accent)), plate: false, progress: -1, badge: "" })),
            [{ id: "downloads", kind: "stack", name: "Downloads", source: Quickshell.iconPath("dynos-downloads"), plate: false, progress: -1, badge: "" },
             { id: "trash", kind: "trash", name: "Trash", source: Quickshell.iconPath(trash.count ? "dynos-trash-full" : "dynos-trash"), plate: false, progress: -1, badge: "" }])
    }
}
