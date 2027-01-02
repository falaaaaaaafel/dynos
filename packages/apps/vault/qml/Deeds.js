.pragma library
.import "Menus.js" as Menus

// What each entry of the menus does. `w` is the window (Space.qml).
const ACTS = {
    "new-window": w => w.newWindow(""),
    "new-tab": w => w.newTab(w.pane.list.folder || w.vault.home),
    "new-folder": w => w.create("folder", [], "New Folder"),
    "new-folder-with": w => w.create("folder", w.pane.list.paths(), "New Folder with Items"),
    "new-file": (w, from) => w.create("file", from ? [from] : [], from ? from.slice(from.lastIndexOf("/") + 1) : "New File.txt"),
    "open": w => w.open(w.pane.list.chosen()),
    "open-tab": w => w.pane.list.chosen().filter(e => e.folder).slice(0, 20).forEach(e => w.newTab(e.path)),
    "open-with": (w, app) => w.vault.openWith(app, w.pane.list.paths()),
    "always-with": (w, app) => w.vault.openWith(app, w.pane.list.paths(), true),
    "reveal": w => { let e = w.pane.list.chosen(1)[0]; const to = e && e.link && w.vault.original ? w.vault.original(e.path) : ""; if (to) e = { path: to }; if (e) { w.pane.go(e.path.slice(0, e.path.lastIndexOf("/")) || "/"); w.pane.list.pickPaths([e.path]) } },
    "look": w => w.quickLook(),
    "info": w => w.infoOf(w.pane.list.picks ? w.pane.list.paths().slice(0, 12) : [w.pane.list.folder]),
    "preview": w => w.inspector = !w.inspector,
    "path-bar": w => w.prefer({ pathBar: !w.prefs.pathBar }),
    "status-bar": w => w.prefer({ statusBar: !w.prefs.statusBar }),
    "groups": w => w.change({ grouping: w.pane.options.grouping ? "" : "kind" }),
    "find-new": w => w.find(),
    "full": w => w.screened(),
    "tab-out": w => { const to = w.location; w.closeTab(w.tab); w.newWindow(to) },
    "rename": w => w.pane.list.picks > 1 ? w.renameMany(w.pane.list.paths()) : w.pane.rename(),
    "duplicate": w => w.jobs.start("duplicate", w.pane.list.paths(), w.pane.list.folder),
    "link": w => w.jobs.start("link", w.pane.list.paths(), w.pane.list.folder),
    "convert": w => w.convert(w.pane.list.chosen()),
    "tidy": w => w.tidy(),
    "compress": (w, format) => { const all = w.pane.list.paths(); w.jobs.start("compress", all, w.pane.list.folder, [all.length === 1 ? all[0].slice(all[0].lastIndexOf("/") + 1) : "Archive"], { format: format }) },
    "extract": w => w.jobs.start("extract", w.pane.list.paths(), w.pane.list.folder),
    "tag": (w, name) => { const all = w.pane.list.chosen(); w.tag(name, w.pane.list.paths(), !all.every(e => e.tags.indexOf(name) >= 0)) },
    "favourite": w => { const all = w.pane.list.chosen().filter(e => e.folder).map(e => e.path); (all.length ? all : [w.pane.list.folder]).forEach(p => w.vault.places.addFavourite(p)) },
    "print": w => w.vault.print(w.pane.list.chosen(256).map(e => e.path)),
    "airdrop": w => w.vault.airDrop(w.pane.list.chosen(256).map(e => e.path)),
    "terminal": w => { const e = w.pane.list.chosen(1)[0]; w.vault.terminal(e && e.folder ? e.path : w.pane.list.folder) },
    "restore": w => w.jobs.start("restore", w.pane.list.paths()),
    "trash": w => w.trash(),
    "delete": w => { const all = w.pane.list.paths(); w.sure(all.length === 1 ? "Delete “" + w.pane.list.chosen(1)[0].name + "” for good?" : "Delete " + all.length + " items for good?", "This cannot be undone.", "Delete", () => w.jobs.start("delete", all)) },
    "empty": w => w.prefs.warns === false ? w.jobs.start("empty", []) : w.sure("Empty the Trash?", "Everything in it is deleted for good. This cannot be undone.", "Empty Trash", () => w.jobs.start("empty", [])),
    "save-search": w => w.ask({ title: "Save Search", fields: [{ id: "name", label: "Name", value: w.query.text || "Smart Folder" }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Save", accent: true }] }, (b, v) => { if (b && v.name.trim()) w.vault.places.save(v.name.trim(), w.location) }),
    "close-tab": w => w.closeTab(w.tab),
    "close-window": w => w.closed(),
    "undo": w => w.jobs.undo(),
    "redo": w => w.jobs.redo(),
    "copy": w => w.vault.copy(w.pane.list.paths()),
    "cut": w => w.vault.copy(w.pane.list.paths(), true),
    "paste": w => w.vault.paste(w.pane.list.folder),
    "move-here": w => w.vault.paste(w.pane.list.folder, true),
    "copy-path": w => w.store.copy(w.pane.list.paths().join("\n")),
    "all": w => w.pane.list.pickAll(),
    "none": w => w.pane.list.pickNone(),
    "find": w => w.find(),
    "view": (w, view) => w.change({ view: view }),
    "sort": (w, by) => w.change({ sort: by }),
    "backwards": w => w.change({ backwards: !w.pane.options.backwards }),
    "folders-first": w => w.change({ foldersFirst: w.pane.options.foldersFirst === false }),
    "group": (w, by) => w.change({ grouping: by }),
    "hidden": w => w.change({ hidden: !w.pane.options.hidden }),
    "bigger": w => w.change({ size: Math.min(256, Math.round((w.pane.options.size || 64) * 1.25)) }),
    "smaller": w => w.change({ size: Math.max(32, Math.round((w.pane.options.size || 64) / 1.25)) }),
    "sidebar": w => w.sidebar = !w.sidebar,
    "split": w => w.page.split = !w.page.split,
    "reload": w => w.pane.list.reload(),
    "back": w => w.pane.goBack(),
    "ahead": w => w.pane.goAhead(),
    "up": w => w.pane.goUp(),
    "go": (w, to) => { const known = { Home: w.vault.home }; w.pane.go(known[to] || (to.startsWith("/") || to.indexOf(":") > 0 ? to : w.vault.home + "/" + to)) },
    "go-to": w => w.ask({ title: "Go to Folder", fields: [{ id: "to", label: "", value: w.pane.list.folder || "~/" }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Go", accent: true }] }, (b, v) => {
        if (!b) return
        const to = v.to.trim().replace(/^~(?=\/|$)/, w.vault.home), e = w.vault.entry(to)
        if (e.folder) w.pane.go(to); else if (e.path) { w.pane.go(to.slice(0, to.lastIndexOf("/")) || "/"); w.pane.list.pickPaths([to]) } else w.tell(["There is no “" + v.to.trim() + "”."])
    }),
    "connect": w => w.ask({ title: "Connect to Server", text: "smb://, sftp://, ftp://, dav:// or nfs://, then the name of the server.", fields: [{ id: "uri", label: "Address", value: "smb://" }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Connect", accent: true }] }, (b, v) => {
        if (b) { if (w.vault.places.isServer(v.uri.trim())) w.vault.places.connectTo(v.uri.trim()); else w.tell(["“" + v.uri.trim() + "” is not an address that can be opened."]) }
    }),
    "minimize": w => w.minimized(),
    "zoom": w => w.zoomed(),
    "next-tab": w => w.tab = (w.tab + 1) % w.tabs.count,
    "last-tab": w => w.tab = (w.tab + w.tabs.count - 1) % w.tabs.count,
    "keys": w => w.showKeys(),
    "settings": w => w.settingsWanted(),
    "column": (w, id) => { const have = w.pane.options.columns || []; w.change({ columns: have.some(c => c.id === id) ? have.filter(c => c.id !== id) : have.concat([{ id: id, width: Menus.COLUMNS[id] }]) }) }
}
function run(w, id) {
    const at = id.indexOf(":"), act = ACTS[at < 0 ? id : id.slice(0, at)]
    if (!act) return console.warn("nobody does", id)
    act(w, at < 0 ? "" : id.slice(at + 1))
}
