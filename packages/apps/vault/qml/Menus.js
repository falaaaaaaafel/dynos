.pragma library

// Every menu of Vault, as items for MenuSheet and for the menu bar of the desktop: in the order, with the words and the keys of the Finder, and
// what we have more where a user of a Mac would look for it. `id` is what Space.run() does, `key` how
// it is reached from the keyboard, `also` another key for the same. `s` is what the window looks like now, see Space.state.
const LINE = { line: true }
const VIEWS = [["icons", "as Icons", "layout-grid"], ["list", "as List", "list"], ["columns", "as Columns", "columns-3"], ["gallery", "as Gallery", "gallery-thumbnails"]]
const SORTS = [["name", "Name"], ["kind", "Kind"], ["modified", "Date Modified"], ["created", "Date Created"], ["size", "Size"], ["tags", "Tags"]]
const GROUPS = [["", "None"], ["kind", "Kind"], ["date", "Date Modified"], ["size", "Size"], ["tag", "Tags"]]
const COLUMNS = { modified: 150, created: 150, size: 80, kind: 150, tags: 110 }

function join() {                         // parts with a line between them; no line without something on both sides
    let all = []
    for (const part of arguments) { const some = part.filter(i => i); if (some.length) all = all.concat(all.length ? [LINE] : [], some) }
    return all
}
function choice(id, list, chosen) { return list.map(i => ({ id: id + ":" + i[0], label: i[1], checked: chosen === i[0] })) }
function sorts(s) { return choice("sort", SORTS, s.sort).concat([LINE, { id: "backwards", label: "Reverse Order", checked: s.backwards }, { id: "folders-first", label: "Folders First", checked: s.foldersFirst }]) }
function files(s) { return [{ id: "new-file:", label: "Empty File" }].concat(s.templates.length ? [LINE] : [], s.templates.map(t => ({ id: "new-file:" + t.path, label: t.name }))) }
function tags(s) { return s.colours.map(c => ({ id: "tag:" + c.name, label: c.name, checked: s.entries.length > 0 && s.entries.every(e => e.tags.indexOf(c.name) >= 0) })) }
function packs(s) { return s.formats.map(f => ({ id: "compress:" + f, label: { zip: "ZIP Archive", "7z": "7-Zip Archive", "tar.gz": "Tar Archive (gzip)", "tar.zst": "Tar Archive (Zstandard)" }[f] || f })) }
function apps(list) {
    if (!list.length) return [{ label: "No app is known for this", off: true }]
    const item = a => ({ id: "open-with:" + a.id, label: a.name + (a.standard ? " (default)" : "") })
    return list.filter(a => a.standard).map(item).concat(list.some(a => a.standard) && list.length > 1 ? [LINE] : [], list.filter(a => !a.standard).map(item), [LINE, { label: "Always Open With", items: list.map(a => ({ id: "always-with:" + a.id, label: a.name, checked: a.standard })) }])
}

// What the button to share opens, and what the menus call Share.
function shares(s) { return s.picks === 0 || s.trash ? [] : join([s.sends ? { id: "send", label: "Send to Device…" } : null], [{ id: "copy", label: "Copy" }, { id: "copy-path", label: "Copy as Pathname" }, s.prints ? { id: "print", label: "Print" } : null]) }
// Seven dots in one row, as MenuSheet draws them, and the names of all in a menu.
function dots(s) { return { dots: s.colours.map(c => ({ id: "tag:" + c.name, label: c.name, color: c.colour, on: s.entries.length > 0 && s.entries.every(e => e.tags.indexOf(c.name) >= 0) })) } }
function archive(s) { return "compress:" + (s.formats.indexOf("zip") >= 0 ? "zip" : s.formats[0]) }
// What is done to the files themselves. The Finder gathers that, too.
function quick(s) { return [s.converts ? { id: "convert", label: "Convert…", key: "⇧⌘K" } : null, s.archives && s.folder ? { id: "extract", label: "Extract" } : null, s.formats.length > 1 && s.folder ? { label: "Compress As", items: packs(s) } : null, s.prints ? { id: "print", label: "Print", key: "⌘P" } : null].filter(i => i) }

function all(s) {
    const none = s.picks === 0, here = s.folder !== "", item = (id, label, key, off, also) => ({ id: id, label: label, key: key, off: off || undefined, also: also }), tick = (id, label, key, on) => ({ id: id, label: label, key: key, checked: on }), turn = (id, what, key, on, also) => item(id, (on ? "Hide " : "Show ") + what, key, false, also)
    const one = s.picks === 1, alias = one && s.entries[0].link === true
    return [
        { title: "File", items: join(
            [item("new-window", "New Vault Window", "⌘N"), item("new-folder", "New Folder", "⇧⌘N", !here), item("new-folder-with", "New Folder with Selection", "⌃⌘N", none || !here), item("find-new", "New Smart Folder", ""), item("new-tab", "New Tab", "⌘T"), { label: "New File", items: files(s), off: !here || undefined },
                item("open", "Open", "⌘O", none, "⌘↓"), item("open-tab", "Open in New Tab", "⌃⌘O", !s.folders), item("close-tab", s.tabs > 1 ? "Close Tab" : "Close Window", "⌘W"), s.tabs > 1 ? item("close-window", "Close Window", "⇧⌘W") : null],
            [item("info", "Get Info", "⌘I"), item("rename", "Rename", "", none || s.trash), item(s.formats.length ? archive(s) : "compress:", "Compress", "", none || !here || !s.formats.length), item("duplicate", "Duplicate", "⌘D", none || !here), item("link", "Make Alias", "⌃⌘A", none || !here, "⌘L"), item("look", "Quick Look", "⌘Y", none), item("print", "Print", "⌘P", !s.prints || s.trash)],
            [{ label: "Share", items: shares(s), off: none || s.trash || undefined }, s.sends ? item("send", "Send to Device…", "⇧⌘R", none || s.trash) : null, item("convert", "Convert…", "⇧⌘K", !s.converts), { label: "Compress As", items: packs(s), off: none || !here || !s.formats.length || undefined }, item("extract", "Extract", "", !s.archives || !here), item("tidy", "Tidy Up Downloads…", "", !s.tidies)],
            [item("reveal", "Show Original", alias ? "⌘R" : "", !alias && !(one && s.search)), item("favourite", "Add to Sidebar", "⌃⌘T", !s.folders && !here)],
            [s.trash ? item("restore", "Put Back", "", none) : null, item("trash", "Move to Trash", "⌘⌫", none || s.trash), item("delete", "Delete Immediately…", "⌥⌘⌫", none), item("empty", "Empty Trash…", "⇧⌘⌫")],
            [item("find", "Find", "⌘F"), item("save-search", "Save Search…", "⌘S", !s.search)],
            [{ label: "Tags", items: tags(s), off: none || undefined }]) },
        { title: "Edit", items: join(
            [item("undo", s.undo ? "Undo " + s.undo : "Undo", "⌘Z", !s.undo), item("redo", s.redo ? "Redo " + s.redo : "Redo", "⇧⌘Z", !s.redo)],
            [item("cut", "Cut", "⌘X", none), item("copy", "Copy", "⌘C", none), item("copy-path", "Copy as Pathname", "⌃⌘C", none), item("paste", "Paste", "⌘V", !s.canPaste || !here), item("move-here", "Move Here", "⌥⌘V", !s.canPaste || !here), item("all", "Select All", "⌘A"), item("none", "Deselect All", "⌥⌘A", none, "⇧⌘A")],
            [item("settings", "Settings…", "⌘,")]) },
        { title: "View", items: join(
            VIEWS.map((v, i) => tick("view:" + v[0], v[1], "⌘" + (i + 1), s.view === v[0])),
            [tick("groups", "Use Groups", "⌃⌘0", s.grouping !== ""), { label: "Group By", items: choice("group", GROUPS, s.grouping) }, { label: "Sort By", items: sorts(s) }],
            [item("bigger", "Larger Icons", "⌘+", s.view !== "icons", "⌘="), item("smaller", "Smaller Icons", "⌘−", s.view !== "icons", "⌘-")],
            [turn("sidebar", "Sidebar", "⌥⌘S", s.sidebar, "⌃⌘S"), turn("preview", "Preview", "⇧⌘P", s.preview), turn("path-bar", "Path Bar", "⌥⌘P", s.pathBar), turn("status-bar", "Status Bar", "⌘/", s.statusBar)],
            [turn("hidden", "Hidden Files", "⇧⌘.", s.hidden), tick("split", "Split View", "⌘\\", s.split), item("reload", "Reload", alias ? "" : "⌘R")],
            [item("full", s.full ? "Exit Full Screen" : "Enter Full Screen", "⌃⌘F")]) },
        { title: "Go", items: join(
            [item("back", "Back", "⌘[", !s.back), item("ahead", "Forward", "⌘]", !s.ahead), item("up", "Enclosing Folder", "⌘↑", !s.up)],
            [item("go:recent:", "Recents", "⇧⌘F"), item("go:Documents", "Documents", "⇧⌘O"), item("go:Desktop", "Desktop", "⇧⌘D"), item("go:Downloads", "Downloads", "⌥⌘L"), item("go:Home", "Home", "⇧⌘H"), item("go:/", "Computer", "⇧⌘C"), item("go:trash:", "Trash", "")],
            [item("go-to", "Go to Folder…", "⇧⌘G"), item("connect", "Connect to Server…", "⌘K")]) },
        { title: "Window", items: join([item("minimize", "Minimize", "⌘M"), item("zoom", "Zoom", "")], [item("last-tab", "Show Previous Tab", "⇧⌘[", s.tabs < 2), item("next-tab", "Show Next Tab", "⇧⌘]", s.tabs < 2), item("tab-out", "Move Tab to New Window", "", s.tabs < 2)]) },
        { title: "Help", items: [item("keys", "Keyboard Shortcuts", "")] }
    ]
}

// On files. `list`: the apps that open them.
function chosen(s, list) {
    const one = s.picks === 1, many = s.picks + " Items"
    if (s.trash) return join([{ id: "restore", label: "Put Back" }], [{ id: "delete", label: "Delete Immediately…", key: "⌥⌘⌫" }, { id: "empty", label: "Empty Trash…" }], [{ id: "info", label: "Get Info", key: "⌘I" }, { id: "look", label: "Quick Look", key: "Space" }], [{ id: "copy", label: "Copy", key: "⌘C" }])
    const more = quick(s)
    return join(
        [!one && s.folder ? { id: "new-folder-with", label: "New Folder with Selection (" + many + ")" } : null],
        [{ id: "open", label: "Open", key: "⌘O" }, s.folders ? { id: "open-tab", label: "Open in New Tab", key: "⌃⌘O" } : { label: "Open With", items: apps(list) }, s.folder || !one ? null : { id: "reveal", label: "Show in Enclosing Folder" }],
        [{ id: "trash", label: "Move to Trash", key: "⌘⌫" }],
        [{ id: "info", label: "Get Info", key: "⌘I" }, { id: "rename", label: one ? "Rename" : "Rename…", key: one ? "↩" : "" }, s.formats.length && s.folder ? { id: archive(s), label: one ? "Compress “" + short(s.entries[0].name) + "”" : "Compress" } : null, s.folder ? { id: "duplicate", label: "Duplicate", key: "⌘D" } : null, s.folder ? { id: "link", label: "Make Alias", key: "⌃⌘A" } : null, { id: "look", label: "Quick Look", key: "Space" }],
        [{ id: "copy", label: "Copy", key: "⌘C" }, { id: "copy-path", label: "Copy as Pathname", key: "⌃⌘C" }, s.sends ? { id: "send", label: "Send to Device…", key: "⇧⌘R" } : null],
        [dots(s), { label: "Tags", items: tags(s) }],
        [more.length ? { label: "Quick Actions", items: more } : null, one && s.folders ? { id: "favourite", label: "Add to Sidebar", key: "⌃⌘T" } : null, one && s.folders && s.terminal ? { id: "terminal", label: "Open in Quantum" } : null])
}
function short(name) { return name.length > 26 ? name.slice(0, 12) + "…" + name.slice(-12) : name } // a menu is not as wide as a name may be long
// On the empty space of a folder.
function space(s) {
    if (s.trash) return [{ id: "empty", label: "Empty Trash…" }]
    return join(s.folder ? [{ id: "new-folder", label: "New Folder", key: "⇧⌘N" }, { label: "New File", items: files(s) }] : [], s.folder ? [{ id: "info", label: "Get Info", key: "⌘I" }] : [],
        s.canPaste && s.folder ? [{ id: "paste", label: "Paste", key: "⌘V" }, { id: "move-here", label: "Move Here", key: "⌥⌘V" }] : [],
        s.downloads ? [{ id: "tidy", label: "Tidy Up Downloads…" }] : [],
        [{ label: "View", items: choice("view", VIEWS, s.view) }, { id: "groups", label: "Use Groups", checked: s.grouping !== "" }, { label: "Group By", items: choice("group", GROUPS, s.grouping) }, { label: "Sort By", items: sorts(s) }], s.folder ? [{ id: "favourite", label: "Add to Sidebar", key: "⌃⌘T" }, s.terminal ? { id: "terminal", label: "Open in Quantum" } : null] : [])
}
function heads(columns) { return Object.keys(COLUMNS).map(c => ({ id: "column:" + c, label: SORTS.find(s => s[0] === c)[1], checked: columns.some(have => have.id === c) })) }
function place(row) {                     // on a row of the sidebar
    return join([row.location ? { id: "open", label: "Open" } : { id: "open", label: "Connect" }, row.location ? { id: "open-tab", label: "Open in New Tab" } : null],
        [row.ejects ? { id: "eject", label: "Eject" } : null, row.own ? { id: "drop", label: "Remove from Sidebar" } : null, row.search ? { id: "forget", label: "Remove Smart Folder" } : null, row.id === "trash:" ? { id: "empty", label: "Empty Trash…", danger: true } : null])
}

// ---- keys ----------------------------------------------------------------------------------------------------------------------
// Command arrives as Meta, or as Control where dynOS translates it for apps: both are ⌘.
const NAMES = {}
NAMES[Qt.Key_Backspace] = NAMES[Qt.Key_Delete] = "⌫"; NAMES[Qt.Key_Up] = "↑"; NAMES[Qt.Key_Down] = "↓"; NAMES[Qt.Key_Left] = "←"; NAMES[Qt.Key_Right] = "→"
const PLAIN = { "{": "[", "}": "]", "<": ",", ">": ".", "|": "\\", "_": "-" }
function pressed(e) {
    const sign = NAMES[e.key] || (e.key > 32 && e.key < 127 ? String.fromCharCode(e.key) : "")
    if (!sign || !(e.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) return ""
    const both = Qt.ControlModifier | Qt.MetaModifier  // the one that is not Command is Control then, whichever it is
    return ((e.modifiers & both) === both ? "⌃" : "") + (e.modifiers & Qt.AltModifier ? "⌥" : "") + (e.modifiers & Qt.ShiftModifier && sign !== "+" ? "⇧" : "") + "⌘" + (PLAIN[sign] || sign)
}
function find(menus, key) { for (const m of menus) for (const i of m.items) if (key && (i.key === key || i.also === key)) return i; return null }
// What may happen while something is typed: nothing that touches the files.
function harmless(id) { return /^(new-window|new-tab|close|next-tab|last-tab|tab-out|find|view|sidebar|preview|path-bar|status-bar|split|back|ahead|up|go|minimize|zoom|full|keys|settings)/.test(id) }
