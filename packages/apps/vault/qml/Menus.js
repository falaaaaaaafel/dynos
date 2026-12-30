.pragma library

// Every menu of Vault, as items for MenuSheet and for the menu bar of the desktop. `id` is what Space.run() does, `key` how
// it is reached from the keyboard, `also` another key for the same. `s` is what the window looks like now, see Space.state.
const LINE = { line: true }
const VIEWS = [["icons", "as Icons"], ["list", "as List"], ["columns", "as Columns"], ["gallery", "as Gallery"]]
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

function all(s) {
    const none = s.picks === 0, here = s.folder !== "", item = (id, label, key, off, also) => ({ id: id, label: label, key: key, off: off || undefined, also: also }), tick = (id, label, key, on) => ({ id: id, label: label, key: key, checked: on })
    return [
        { title: "File", items: join(
            [item("new-window", "New Window", "⌘N"), item("new-tab", "New Tab", "⌘T"), item("new-folder", "New Folder", "⇧⌘N", !here), item("new-folder-with", "New Folder with Selection", "", none || !here), { label: "New File", items: files(s), off: !here || undefined }],
            [item("open", "Open", "⌘O", none, "⌘↓"), item("open-tab", "Open in New Tab", "⇧⌘T", !s.folders), item("look", "Quick Look", "⌘Y", none), item("info", "Get Info", "⌘I")],
            [item("rename", "Rename", "", none || s.trash), item("duplicate", "Duplicate", "⌘D", none || !here), item("link", "Make Link", "⌘L", none || !here), item("convert", "Convert…", "⇧⌘K", !s.converts), { label: "Compress", items: packs(s), off: none || !here || !s.formats.length || undefined }, item("extract", "Extract", "", !s.archives || !here), { label: "Tags", items: tags(s), off: none || undefined }],
            [item("save-search", "Save Search…", "⌘S", !s.search)],
            [s.trash ? item("restore", "Put Back", "", none) : null, item("trash", "Move to Trash", "⌘⌫", none || s.trash), item("delete", "Delete Immediately…", "⌥⌘⌫", none), item("empty", "Empty Trash…", "⇧⌘⌫")],
            [item("close-tab", s.tabs > 1 ? "Close Tab" : "Close Window", "⌘W"), s.tabs > 1 ? item("close-window", "Close Window", "⇧⌘W") : null]) },
        { title: "Edit", items: join(
            [item("undo", s.undo ? "Undo " + s.undo : "Undo", "⌘Z", !s.undo), item("redo", s.redo ? "Redo " + s.redo : "Redo", "⇧⌘Z", !s.redo)],
            [item("cut", "Cut", "⌘X", none), item("copy", "Copy", "⌘C", none), item("paste", "Paste", "⌘V", !s.canPaste || !here), item("move-here", "Move Here", "⌥⌘V", !s.canPaste || !here), item("copy-path", "Copy Path", "⌥⌘C", none)],
            [item("all", "Select All", "⌘A"), item("none", "Deselect All", "⇧⌘A", none)],
            [item("find", "Find", "⌘F")]) },
        { title: "View", items: join(
            VIEWS.map((v, i) => tick("view:" + v[0], v[1], "⌘" + (i + 1), s.view === v[0])),
            [{ label: "Sort By", items: sorts(s) }, { label: "Group By", items: choice("group", GROUPS, s.grouping) }],
            [item("bigger", "Larger Icons", "⌘+", s.view !== "icons", "⌘="), item("smaller", "Smaller Icons", "⌘−", s.view !== "icons", "⌘-")],
            [tick("sidebar", "Sidebar", "⌥⌘S", s.sidebar), tick("split", "Split View", "⌘\\", s.split), tick("hidden", "Hidden Files", "⇧⌘.", s.hidden), item("reload", "Reload", "⌘R")]) },
        { title: "Go", items: join(
            [item("back", "Back", "⌘[", !s.back), item("ahead", "Forward", "⌘]", !s.ahead), item("up", "Enclosing Folder", "⌘↑", !s.up)],
            [item("go:recent:", "Recents", "⇧⌘F"), item("go:Documents", "Documents", "⇧⌘O"), item("go:Desktop", "Desktop", "⇧⌘D"), item("go:Downloads", "Downloads", "⌥⌘L"), item("go:Home", "Home", "⇧⌘H"), item("go:/", "Computer", "⇧⌘C"), item("go:trash:", "Trash", "")],
            [item("go-to", "Go to Folder…", "⇧⌘G"), item("connect", "Connect to Server…", "⌘K")]) },
        { title: "Window", items: join([item("minimize", "Minimize", "⌘M"), item("zoom", "Zoom", "")], [item("next-tab", "Show Next Tab", "⇧⌘]", s.tabs < 2), item("last-tab", "Show Previous Tab", "⇧⌘[", s.tabs < 2)]) },
        { title: "Help", items: [item("keys", "Keyboard Shortcuts", "")] }
    ]
}

// On files. `list`: the apps that open them.
function chosen(s, list) {
    const one = s.picks === 1, many = s.picks + " Items"
    if (s.trash) return join([{ id: "restore", label: "Put Back" }, { id: "look", label: "Quick Look", key: "Space" }, { id: "info", label: "Get Info", key: "⌘I" }], [{ id: "delete", label: "Delete Immediately…", key: "⌥⌘⌫", danger: true }, { id: "empty", label: "Empty Trash…", danger: true }])
    return join(
        [{ id: "open", label: "Open", key: "⌘O" }, s.folders ? { id: "open-tab", label: "Open in New Tab", key: "⇧⌘T" } : { label: "Open With", items: apps(list) }, s.folder ? null : { id: "reveal", label: "Show in Its Folder", off: !one || undefined }],
        [{ id: "look", label: "Quick Look", key: "Space" }, { id: "info", label: "Get Info", key: "⌘I" }, { id: "rename", label: one ? "Rename" : "Rename " + many + "…", key: one ? "↩" : "" }],
        [{ id: "copy", label: "Copy", key: "⌘C" }, { id: "copy-path", label: "Copy Path", key: "⌥⌘C" }, s.folder ? { id: "duplicate", label: "Duplicate", key: "⌘D" } : null, s.folder ? { id: "link", label: "Make Link", key: "⌘L" } : null],
        [s.converts ? { id: "convert", label: "Convert…", key: "⇧⌘K" } : null, s.archives ? { id: "extract", label: "Extract" } : null, s.formats.length && s.folder ? { label: one ? "Compress" : "Compress " + many, items: packs(s) } : null, !one && s.folder ? { id: "new-folder-with", label: "New Folder with Selection" } : null],
        [{ label: "Tags", items: tags(s) }, one && s.folders ? { id: "favourite", label: "Add to Sidebar" } : null, one && s.folders && s.terminal ? { id: "terminal", label: "Open in Quantum" } : null],
        [{ id: "trash", label: "Move to Trash", key: "⌘⌫" }])
}
// On the empty space of a folder.
function space(s) {
    if (s.trash) return [{ id: "empty", label: "Empty Trash…", danger: true }]
    return join(s.folder ? [{ id: "new-folder", label: "New Folder", key: "⇧⌘N" }, { label: "New File", items: files(s) }] : [], s.canPaste && s.folder ? [{ id: "paste", label: "Paste", key: "⌘V" }, { id: "move-here", label: "Move Here", key: "⌥⌘V" }] : [],
        [{ label: "Sort By", items: sorts(s) }, { label: "Group By", items: choice("group", GROUPS, s.grouping) }], s.folder ? [{ id: "info", label: "Get Info", key: "⌘I" }, { id: "favourite", label: "Add to Sidebar" }, s.terminal ? { id: "terminal", label: "Open in Quantum" } : null] : [])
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
    return (e.modifiers & Qt.AltModifier ? "⌥" : "") + (e.modifiers & Qt.ShiftModifier && sign !== "+" ? "⇧" : "") + "⌘" + (PLAIN[sign] || sign)
}
function find(menus, key) { for (const m of menus) for (const i of m.items) if (key && (i.key === key || i.also === key)) return i; return null }
// What may happen while something is typed: nothing that touches the files.
function harmless(id) { return /^(new-window|new-tab|close|next-tab|last-tab|find|view|sidebar|split|back|ahead|up|go|minimize|zoom|keys)/.test(id) }
function standard(key) {                  // "⇧⌘N" as Qt writes it, for a menu bar that somebody else draws
    return key ? (key.includes("⌘") ? "Ctrl+" : "") + (key.includes("⌥") ? "Alt+" : "") + (key.includes("⇧") ? "Shift+" : "") + key.replace(/[⌘⌥⇧]/g, "").replace("⌫", "Backspace").replace("↑", "Up").replace("↓", "Down").replace("−", "-") : ""
}
