.pragma library

// Every menu of Prism, as items for MenuSheet and for the menu bar of the desktop. `id` is what Space.run() does, `key` how it is
// reached from the keyboard, `also` another key for the same. `s` is what the window looks like now, see Space.now.
const LINE = { line: true }
const SIDES = [["pages", "Thumbnails", "⌥⌘2", "gallery-thumbnails"], ["contents", "Table of Contents", "⌥⌘3", "list-tree"], ["notes", "Highlights and Notes", "⌥⌘4", "message-circle"], ["marks", "Bookmarks", "⌥⌘5", "bookmark"], ["found", "Search Results", "", "search"]]
const TOOLS = [["sketch", "Sketch"], ["pen", "Pen"], ["marker", "Marker"], ["highlight", "Highlight"], ["underline", "Underline"], ["strike", "Strikethrough"], ["text", "Text"], ["note", "Note"], ["line", "Line"], ["arrow", "Arrow"], ["rect", "Rectangle"], ["oval", "Oval"], ["polygon", "Polygon"], ["star", "Star"], ["speech", "Speech Bubble"], ["loupe", "Loupe"], ["spot", "Mask"], ["step", "Number"], ["stamp", "Stamp"], ["tick", "Checkmark"], ["redact", "Redact"], ["length", "Length"], ["angle", "Angle"]]
const PAPERS = [["a4", "A4", 595.28, 841.89], ["a5", "A5", 419.53, 595.28], ["a3", "A3", 841.89, 1190.55], ["letter", "US Letter", 612, 792], ["square", "Square", 595.28, 595.28], ["wide", "Slide 16:9", 960, 540]]
const RATIOS = [["0", "Freeform"], ["own", "Original"], ["1", "Square"], ["1.5", "3 : 2"], ["1.3333", "4 : 3"], ["1.7778", "16 : 9"], ["1.25", "5 : 4"], ["1.4142", "A4"]]

function turn(id, what, key, on, off, also) { return { id: id, label: (on ? "Hide " : "Show ") + what, key: key || "", off: off || undefined, also: also } }
// What the button of the sidebar opens: what it shows, and how the pages lie.
function sides(s) {
    return join([turn("sidebar", "Sidebar", "⌥⌘1", s.sidebar)], SIDES.filter(x => s.pdf ? x[0] !== "found" || s.hits > 0 : x[0] === "pages" || x[0] === "notes").map(x => tick("side:" + x[0], x[1], x[2], s.sidebar && s.side === x[0])).concat([tick("table", "Contact Sheet", "⌥⌘6", s.table, !s.any)]), s.pdf ? flows(s) : [])
}
function flows(s) { return [tick("flow", "Continuous Scroll", "⌘1", s.flowing && !s.two, !s.pdf), tick("single", "Single Page", "⌘2", !s.flowing && !s.two, !s.pdf), tick("two", "Two Pages", "⌘3", s.two, !s.pdf)] }
function strokes(s) { return ["highlight", "underline", "strike"].map(t => tool(s, t)) }
function join() {                         // parts with a line between them; no line without something on both sides
    let all = []
    for (const part of arguments) { const some = part.filter(i => i); if (some.length) all = all.concat(all.length ? [LINE] : [], some) }
    return all
}
function item(id, label, key, off, also) { return { id: id, label: label, key: key || "", off: off || undefined, also: also } }
function tick(id, label, key, on, off) { return { id: id, label: label, key: key || "", checked: on === true, off: off || undefined } }
function tool(s, id) { const t = TOOLS.find(x => x[0] === id); return tick("tool:" + id, t[1], "", s.tool === id, !s.notes_) }

function align() { return join([item("align:left", "Left"), item("align:middle", "Center"), item("align:right", "Right")], [item("align:top", "Top"), item("align:centre", "Middle"), item("align:bottom", "Bottom")], [item("align:across", "Distribute Horizontally"), item("align:down", "Distribute Vertically")]) }
function arrange(s) { return join([item("order:front", "Bring to Front", "⌥⌘]"), item("order:up", "Bring Forward"), item("order:down", "Send Backward"), item("order:back", "Send to Back", "⌥⌘[")], [{ label: "Align", items: align() }], [item("group", "Group", "", s.chosen < 2), item("ungroup", "Ungroup")]) }
function shapes(s) { return ["line", "arrow", "rect", "oval", "polygon", "star", "speech", "loupe", "spot", "step"].map(t => tool(s, t)) }
function areas(s) { const a = (id, label) => tick("tool:area-" + id, label, "", s.tool === "area-" + id, !s.picture); return [a("rect", "Rectangular Selection"), a("oval", "Elliptical Selection"), a("lasso", "Lasso Selection"), a("wand", "Instant Alpha")] }
function recents(s) { return s.recents.length ? s.recents.slice(0, 12).map(r => item("open:" + r.path, r.name)).concat([LINE, item("forget-recents", "Clear Menu")]) : [{ label: "No Recent Items", off: true }] }

function all(s) {
    const none = !s.any, pdf = s.pdf, pic = s.picture, many = s.picks > 1
    return [
        { title: "File", items: join(
            [item("new-pasted", "New from Clipboard", "⌘N", !s.canPaste), { label: "New Blank Document", items: PAPERS.map(p => item("new-blank:" + p[0], p[1])) }, item("new-window", "New Window", "⇧⌘N")],
            [item("open", "Open…", "⌘O"), { label: "Open Recent", items: recents(s) }, item("open-around", "Open All Images in Folder", "", !pic || !s.path)],
            [item("close-tab", s.tabs > 1 ? "Close Tab" : "Close Window", "⌘W"), s.tabs > 1 ? item("close-window", "Close Window", "⇧⌘W") : null, item("save", "Save", "⌘S", !s.dirty && s.path !== ""), item("save-as", "Save As…", "⇧⌘S", none), item("revert", "Revert to Original", "", !s.original)],
            [item("export", "Export…", "⇧⌘E", none), item("export-pdf", "Export as PDF…", "", none || !pic), item("squeeze", "Reduce File Size…", "", none || !pdf), item("split", "Split PDF…", "", none || !pdf || s.count < 2)],
            [item("copy-file", "Copy File", "", !s.path), item("show", "Show in Vault", "", !s.path), item("open-with", "Open With…", "", !s.path)],
            [item("print", "Print…", "⌘P", none || !s.mayPrint)],
            [item("bin", "Move to Trash", "⌘⌫", !pic || !s.path)]) },
        { title: "Edit", items: join(
            [item("undo", s.undo ? "Undo " + s.undo : "Undo", "⌘Z", !s.undo), item("redo", s.redo ? "Redo " + s.redo : "Redo", "⇧⌘Z", !s.redo)],
            [item("cut", "Cut", "⌘X", !s.chosen), item("copy", "Copy", "⌘C", none), item("paste", "Paste", "⌘V", none || !s.canPaste), item("duplicate", s.chosen ? "Duplicate" : pdf ? "Duplicate Page" : "Duplicate Image", s.chosen ? "⌘D" : "", none), item("delete", s.chosen ? "Delete" : pdf ? "Delete Page" : "Remove from Window", "", none || !s.chosen && s.count < 2)],
            [item("all", "Select All", "⌘A", none), item("all-marks", "Select All Annotations", "⌥⌘A", !s.marks)],
            [item("find", "Find…", "⌘F", none), item("find-next", "Find Next", "⌘G", !s.hits), item("find-last", "Find Previous", "⇧⌘G", !s.hits), item("find-this", "Use Selection for Find", "⌘E", !s.text)],
            [{ label: "Arrange", items: arrange(s), off: !s.chosen || undefined }],
            [item("settings", "Settings…", "⌘,")]) },
        { title: "View", items: join(
            [tick("flow", "Continuous Scroll", "⌘1", s.flowing && !s.two, !pdf), tick("single", "Single Page", "⌘2", !s.flowing && !s.two, !pdf), tick("two", "Two Pages", "⌘3", s.two, !pdf), tick("cover", "Show Cover Page Separately", "", s.cover, !pdf || !s.two), tick("table", "Contact Sheet", "⌥⌘6", s.table, none)],
            [item("bigger", "Zoom In", "⌘+", none, "⌘="), item("smaller", "Zoom Out", "⌘−", none, "⌘-"), item("actual", "Actual Size", "⌘0", none), tick("fit", "Zoom to Fit", "⌘9", s.fit === "fit", none), tick("fit-width", "Zoom to Width", "⌘8", s.fit === "width", none), item("fit-area", "Zoom to Selection", "⌘*", !s.chosen && !s.text && !s.area)],
            [turn("sidebar", "Sidebar", "⌥⌘1", s.sidebar, false, "⌥⌘S"), { label: "Show in Sidebar", items: SIDES.map(x => tick("side:" + x[0], x[1], x[2], s.sidebar && s.side === x[0])) }],
            [turn("mark-bar", "Markup Toolbar", "⇧⌘A", s.marking, none)],
            [item("compare", "Compare", "⌥⌘K", none || (s.count < 2 && s.tabs < 2)), s.moving ? tick("reel", "Play Animation", "", s.reeling) : null],
            [item("slides", "Slideshow", "⇧⌘F", none), item("full", s.full ? "Exit Full Screen" : "Enter Full Screen", "⌃⌘F", false, "⌥⌘F")]) },
        { title: "Go", items: join(
            [item("last", pdf ? "Previous Page" : "Previous Image", "⌘↑", none || s.current < 1, "⌥↑"), item("next", pdf ? "Next Page" : "Next Image", "⌘↓", none || s.current >= s.count - 1, "⌥↓"), item("first", pdf ? "First Page" : "First Image", "", none), item("end", pdf ? "Last Page" : "Last Image", "", none), item("go-to", "Go to Page…", "⌥⌘G", none)],
            [item("back", "Back", "⌘[", !s.back), item("ahead", "Forward", "⌘]", !s.ahead)],
            [item("bookmark", s.marked ? "Remove Bookmark" : "Add Bookmark", s.chosen ? "⌘B" : "⌘D", none, s.chosen ? "" : "⌘B")].concat(s.bookmarks.slice(0, 20).map(b => item("page:" + b.index, b.name)))) },
        { title: "Tools", items: join(
            [turn("info", "Inspector", "⌘I", s.panel === "info", none), turn("loupe", "Magnifier", "`", s.loupe, none), item("light", "Adjust Color…", "⇧⌘C", !pic), item("resize", "Adjust Size…", "⌥⌘I", !pic), turn("colours", "Color Values", "⌥⌘P", s.panel === "colour", none)],
            [tick("tool:", "Select", "⌘;", s.tool === "", none), tick("tool:hand", "Hand", "", s.tool === "hand", none)],
            [{ label: "Annotate", off: none || !s.notes_ || undefined, items: join(["highlight", "underline", "strike", "note", "text"].map(t => tool(s, t)), ["sketch", "pen", "marker"].map(t => tool(s, t)), shapes(s), [tool(s, "stamp"), tool(s, "tick")]) }, item("sign", "Add Signature…", "", none || !s.notes_), tick("tool:redact", "Redact", "", s.tool === "redact", none || !s.change), item("redact-words", "Find and Redact…", "", none || !s.change)],
            [{ label: "Measure", off: none || undefined, items: join([tool(s, "length"), tool(s, "angle")], [item("calibrate", "Set Scale…", "", s.kind !== "length"), item("uncalibrate", "Remove Scale", "", !s.measured)]) }],
            [item("rotate:-1", "Rotate Left", "⌘L", none || !s.change, "⌥⌘L"), item("rotate:1", "Rotate Right", "⌘R", none || !s.change), item("mirror:0", "Flip Horizontal", "", !pic), item("mirror:1", "Flip Vertical", "", !pic)],
            [tick("crop", "Crop", "⌘K", s.cropping, none || !s.change), pdf ? item("uncrop", "Remove Crop", "", !s.cropped) : null, { label: "Selection Tools", off: !pic || undefined, items: areas(s) }, { label: "Selection", off: !s.area || undefined, items: selection() }, item("ground", "Remove Background", "⇧⌘K", !pic), item("invert", "Invert Colors", "", !pic)],
            pdf ? [{ label: "Insert", off: !s.change || undefined, items: [item("insert-blank", "Blank Page"), item("insert-files", "Page from File…")] }, item("prints", "Page Numbers and Watermark…", "", !s.change), item("details", "Document Properties…", "", !s.change), item("lock", s.locked ? "Password and Permissions…" : "Set Password…", "", !s.change)] : [],
            [item("read", pdf ? "Make Text Searchable" : "Recognize Text", "", !s.reads), item("copy-text", "Copy All Text", "", none || !s.mayCopy)],
            [item("forget:1", "Remove Location Info", "", !pic), item("forget:2", "Remove Camera Info", "", !pic), item("clean", "Remove Document Metadata", "", none || !pdf)]) },
        { title: "Window", items: join([item("minimize", "Minimize", "⌘M"), item("zoom", "Zoom", "")], [item("next-tab", "Show Next Tab", "⇧⌘]", s.tabs < 2), item("last-tab", "Show Previous Tab", "⇧⌘[", s.tabs < 2)]) },
        { title: "Help", items: [item("keys", "Keyboard Shortcuts", "⌘/")] }
    ]
}
function selection() { return join([item("copy", "Copy", "⌘C"), item("crop-area", "Crop to Selection"), item("cut-out", "Crop to Shape"), item("erase", "Erase"), item("opposite", "Invert Selection")], [item("blur", "Blur"), item("pixelate", "Pixelate")]) }

// On a page. `kind`: what lies under the pointer, see Bench.over(); u: the place.
function here(s, kind, link) {
    if (link && link.url) return [item("open-link", "Open Link"), item("copy-link", "Copy Link")]
    if (s.chosen && (kind === "move" || kind === "size" || kind === "point")) return join([item("cut", "Cut", "⌘X"), item("copy", "Copy", "⌘C"), item("duplicate", "Duplicate", "⌘D")], s.wordy ? [item("edit", "Edit Text", "↩")] : [], [{ label: "Arrange", items: arrange(s) }], s.kind === "length" ? [item("calibrate", "Set Scale…")] : [], [Object.assign(item("delete", "Delete", ""), { danger: true })])
    if (s.text) return join([item("copy", "Copy", "⌘C", !s.mayCopy)], [item("text:highlight", "Highlight", "", !s.notes_), item("text:underline", "Underline", "", !s.notes_), item("text:strike", "Strikethrough", "", !s.notes_), item("text:redact", "Redact", "", !s.change)], [item("find-this", "Find", "⌘E")])
    if (s.area) return selection()
    return join(
        [item("paste", "Paste", "⌘V", !s.canPaste), item("copy-page", s.pdf ? "Copy Page as Image" : "Copy Image")],
        [item("tool:note", "Add Note", "", !s.notes_), item("tool:text", "Add Text", "", !s.notes_)],
        [item("rotate:-1", "Rotate Left", "⌘L", !s.change), item("rotate:1", "Rotate Right", "⌘R", !s.change)],
        [item("bookmark", s.marked ? "Remove Bookmark" : "Add Bookmark", s.chosen ? "⌘B" : "⌘D"), item("info", "Inspector", "⌘I")])
}
// On a small picture of a page.
function page(s) {
    const n = s.picks, some = n > 1 ? n + (s.pdf ? " Pages" : " Images") : s.pdf ? "Page" : "Image"
    return join(
        [item("rotate:-1", "Rotate Left", "⌘L", !s.change), item("rotate:1", "Rotate Right", "⌘R", !s.change)],
        s.pdf ? [{ label: "Insert", off: !s.change || undefined, items: [item("insert-blank", "Blank Page"), item("insert-files", "Page from File…")] }] : [],
        [item("copy-page", s.pdf ? "Copy as Image" : "Copy Image"), item("page-duplicate", "Duplicate " + some, "", !s.change), item("extract", s.pdf ? "Export " + some + "…" : "Export…"), n === 2 ? item("compare", "Compare", "⌥⌘K") : null, s.pdf ? null : item("show", "Show in Vault", "", !s.path)],
        [Object.assign(item("page-delete", s.pdf ? "Delete " + some : "Remove from Window", "", !s.change || s.count < 2 || n >= s.count && s.pdf), { danger: true })])
}
function more(s) { return join([item("export", "Export…", "⇧⌘E", !s.any), item("print", "Print…", "⌘P", !s.any || !s.mayPrint), item("slides", "Slideshow", "⇧⌘F", !s.any)], [item("crop", "Crop", "⌘K", !s.any || !s.change), s.picture ? item("resize", "Adjust Size…", "⌥⌘I") : item("squeeze", "Reduce File Size…", "", !s.pdf), item("rotate:1", "Rotate Right", "⌘R", !s.any || !s.change)], [tick("info", "Inspector", "⌘I", s.panel === "info", !s.any), tick("loupe", "Magnifier", "`", s.loupe, !s.any), tick("table", "Contact Sheet", "⌥⌘6", s.table, !s.any)], [item("open", "Open…", "⌘O"), item("settings", "Settings…", "⌘,")]) }
function views(s) { return join([tick("flow", "Continuous Scroll", "⌘1", s.flowing && !s.two, !s.pdf), tick("single", "Single Page", "⌘2", !s.flowing && !s.two, !s.pdf), tick("two", "Two Pages", "⌘3", s.two, !s.pdf), tick("cover", "Show Cover Page Separately", "", s.cover, !s.pdf || !s.two)], [item("actual", "Actual Size", "⌘0"), tick("fit", "Zoom to Fit", "⌘9", s.fit === "fit"), tick("fit-width", "Zoom to Width", "⌘8", s.fit === "width")], [25, 50, 100, 150, 200, 400, 800].map(p => item("percent:" + p, p + "%"))) }

const NAMES = { [Qt.Key_Backspace]: "⌫", [Qt.Key_Delete]: "⌦", [Qt.Key_Up]: "↑", [Qt.Key_Down]: "↓", [Qt.Key_Left]: "←", [Qt.Key_Right]: "→" }
const PLAIN = { "{": "[", "}": "]", "_": "-", "?": "/", ":": ";", "<": ",", ">": "." }
function pressed(e) {
    const sign = NAMES[e.key] || (e.key > 32 && e.key < 127 ? String.fromCharCode(e.key) : "")
    const command = Qt.ControlModifier | Qt.MetaModifier
    if (!(e.modifiers & command)) return e.key === Qt.Key_QuoteLeft ? "`" : e.modifiers & Qt.AltModifier && (sign === "↑" || sign === "↓") ? "⌥" + sign : ""
    return ((e.modifiers & command) === command ? "⌃" : "") + (e.modifiers & Qt.AltModifier ? "⌥" : "") + (e.modifiers & Qt.ShiftModifier && sign !== "+" && sign !== "*" ? "⇧" : "") + "⌘" + (PLAIN[sign] || sign)
}
function find(menus, key) {
    for (const m of menus) for (const i of m.items) { if (key && (i.key === key || i.also === key)) return i; if (i.items) for (const k of i.items) if (key && k.key === key) return k }
    return null
}
// What may happen while something is typed: nothing that touches the document.
function harmless(id) { return /^(new-window|open$|close|next-tab|last-tab|find|sidebar|side:|minimize|zoom|keys|settings|save|print|bigger|smaller|actual|fit|full)/.test(id) }
