.pragma library

// The menus of the app in front. Many Linux apps keep their menus to themselves; these are the ones that every Mac app has,
// and each presses the shortcut the app itself listens to. When an app hands over its own (desktop/AppMenus.qml) they take
// the place of these, between the one with its name and Window. `app`: { id, name, windows, active, minimized, full },
// `act`: what the desktop can do (shell.qml). And of its window in front: { kept, displays: [{ name, label }] }, the displays it is not on.
const LINE = { line: true }

function press(act, label, key, shortcut) { return { label: label, key: key, run: () => act.press(shortcut) } }

function system(act) {
    return [
        { label: "About This Mac", run: act.about }, LINE,
        { label: "Constants…", run: () => act.settings() },
        { label: "Software Update…", run: act.update }, LINE,
        { label: "Recent Items", items: act.recents().length ? act.recents() : [{ label: "None", off: true }] }, LINE,
        { label: "Force Quit…", key: "⌥⌘⎋", run: act.forceQuit }, LINE,
        { label: "Sleep", run: () => act.start("systemctl", "suspend") },
        { label: "Restart…", run: () => act.ask("restart") },
        { label: "Shut Down…", run: () => act.ask("shut down") }, LINE,
        { label: "Lock Screen", key: "⌥⌘Q", run: act.lock },
        { label: "Log Out…", key: "⇧⌘Q", run: () => act.ask("log out") }
    ]
}

// `handed`: [{ title, entry, … }] of the app itself, or null. A Mac app brings all of them, the one with its name too.
function join(ours, handed) {
    if (!handed) return ours
    if (handed[0].entry && handed[0].entry.mac) return handed
    const has = title => handed.some(m => m.title.toLowerCase() === title.toLowerCase())
    const help = handed.findIndex(m => /^help$/i.test(m.title)), window = ours.filter(m => m.title === "Window" && !has("Window"))
    return ours.slice(0, 1).concat(help < 0 ? handed.concat(window, ours.filter(m => m.title === "Help")) : handed.slice(0, help).concat(window, handed.slice(help)))
}

// The displays that the window is not on. The one of the computer itself has a name that nobody knows.
function displays(screens, here) {
    return screens.filter(s => s.name !== here).map(s => ({ name: s.name, label: /^(eDP|LVDS|DSI)/.test(s.name) ? "Built-in Display" : s.model || s.name }))
}
function carried(displays, act) {
    const one = (d, label) => ({ label: label, glyph: "monitor", run: () => act.carry(d.name) })
    return displays.length > 1 ? [{ label: "Move to Display", items: displays.map(d => one(d, d.label)) }] : displays.map(d => one(d, "Move to " + d.label))
}

function of(app, act) {
    const none = !app.active, off = items => none ? items.map(i => Object.assign({}, i, { off: true })) : items
    const files = app.id === "org.dynos.Vault", web = /^(firefox|chromium|google-chrome|brave|zen)/.test(app.id), shell = /Quantum|kitty/.test(app.id)
    const p = (label, key, shortcut) => press(act, label, key, shortcut)
    const where = (label, glyph, key, x, y, w, h) => ({ label: label, glyph: glyph, key: key, run: () => act.place(x, y, w, h) })
    const open = app.windows.map(w => ({ label: w.title || app.name, checked: w.address === app.active || undefined, glyph: app.minimized.includes(w.address) ? "arrow-down-to-line" : undefined, run: () => act.focus(w.address) }))
    const menus = [
        { title: app.name, items: [{ label: "About " + app.name, run: () => act.aboutApp(app.id) }, LINE].concat(off([p("Settings…", "⌘,", "super+comma")]), [LINE],
            off([{ label: "Hide " + app.name, key: "⌘H", run: act.hide }]), [{ label: "Hide Others", key: "⌥⌘H", run: act.hideOthers }, { label: "Show All", run: act.showAll }, LINE],
            off([{ label: "Quit " + app.name, key: "⌘Q", run: act.quit }])) },
        { title: "File", items: [{ label: "New Window", key: "⌘N", run: () => none ? act.launch(app.id) : act.press("super+n") }].concat(off(
            web ? [p("New Tab", "⌘T", "super+t"), p("New Private Window", "⇧⌘N", app.id === "firefox" ? "super+shift+p" : "super+shift+n"), p("Open File…", "⌘O", "super+o"), LINE, p("Close Tab", "⌘W", "super+w"), p("Save Page As…", "⌘S", "super+s"), LINE, p("Print…", "⌘P", "super+p")]
            : files ? [p("New Tab", "⌘T", "super+t"), p("New Folder", "⇧⌘N", "super+shift+n"), LINE, p("Open", "⌘O", "super+o"), p("Get Info", "⌘I", "super+i"), p("Duplicate", "⌘D", "super+d"), LINE, p("Move to Trash", "⌘⌫", "super+backspace"), p("Close Window", "⌘W", "super+w")]
            : shell ? [p("New Tab", "⌘T", "super+t"), LINE, p("Close Tab", "⌘W", "super+w")]
            : [p("Open…", "⌘O", "super+o"), LINE, p("Close", "⌘W", "super+w"), p("Save…", "⌘S", "super+s"), p("Save As…", "⇧⌘S", "super+shift+s"), LINE, p("Print…", "⌘P", "super+p")])) },
        { title: "Edit", items: off([p("Undo", "⌘Z", "super+z"), p("Redo", "⇧⌘Z", "super+shift+z"), LINE, p("Cut", "⌘X", "super+x"), p("Copy", "⌘C", "super+c"), p("Paste", "⌘V", "super+v"), p("Select All", "⌘A", "super+a"), LINE, p("Find…", "⌘F", "super+f"), LINE])
            .concat([{ label: "Emoji & Symbols", key: "⌃⌘Space", run: act.emoji }]) },
        { title: "View", items: off([p("Zoom In", "⌘+", "super+equal"), p("Zoom Out", "⌘−", "super+minus"), p("Actual Size", "⌘0", "super+0"), LINE]
            .concat(web ? [p("Reload Page", "⌘R", "super+r"), LINE] : files ? [p("as Icons", "⌘1", "super+1"), p("as List", "⌘2", "super+2"), p("as Columns", "⌘3", "super+3"), p("as Gallery", "⌘4", "super+4"), LINE] : [],
            [{ label: app.full ? "Exit Full Screen" : "Enter Full Screen", key: "⌃⌘F", run: act.fullScreen }])) },
        { title: "Window", items: off([{ label: "Minimize", key: "⌘M", run: act.minimize }, { label: "Zoom", run: act.zoom }, { label: "Center", run: act.center }, { label: "Move & Resize", items: [
            where("Left", "panel-left", "⌃⌘←", 0, 0, 0.5, 1), where("Right", "panel-right", "⌃⌘→", 0.5, 0, 0.5, 1), where("Top", "rows-2", "⌃⌘↑", 0, 0, 1, 0.5), where("Bottom", "panel-bottom", "⌃⌘↓", 0, 0.5, 1, 0.5), LINE,
            where("Top Left", "square", "", 0, 0, 0.5, 0.5), where("Top Right", "square", "", 0.5, 0, 0.5, 0.5), where("Bottom Left", "square", "", 0, 0.5, 0.5, 0.5), where("Bottom Right", "square", "", 0.5, 0.5, 0.5, 0.5), LINE,
            where("Left Third", "columns-3", "⌃⌘1", 0, 0, 1 / 3, 1), where("Middle Third", "columns-3", "⌃⌘2", 1 / 3, 0, 1 / 3, 1), where("Right Third", "columns-3", "⌃⌘3", 2 / 3, 0, 1 / 3, 1),
            where("Left Two Thirds", "columns-2", "⌃⌘4", 0, 0, 2 / 3, 1), where("Right Two Thirds", "columns-2", "⌃⌘5", 1 / 3, 0, 2 / 3, 1), LINE,
            { label: "Return to Previous Size", glyph: "undo-2", run: act.placeBack }] }]
            .concat(carried(app.displays || [], act), [LINE, { label: "Keep on Top", checked: app.kept || undefined, off: app.full || undefined, run: () => act.keep(!app.kept) }]))
            .concat([LINE, { label: "Mission Control", key: "F3", run: act.mission }, { label: "App Windows", key: "⌃↓", run: act.expose }, { label: "Show Desktop", run: act.desktop }], open.length ? [LINE] : [], open) },
        { title: "Help", items: [{ label: "Keyboard Shortcuts", run: act.shortcuts }] }
    ]
    return menus
}
