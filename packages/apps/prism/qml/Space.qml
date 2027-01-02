pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look"
import "Crop.js" as Crop
import "Deeds.js" as Deeds
import "Menus.js" as Menus

// The inside of a window of Prism: its documents, what lies over them, and everything the menus and keys can do. Without the window
// itself, so that it can be drawn alone.
Item {
    id: space
    required property var look
    required property var prism
    required property var store           // remembered(name, otherwise), remember(name, value), copy(text): see Desk
    required property Item frame          // AppFrame
    property var bar: null                // Tools
    signal newWindow(var urls)
    signal closed()
    signal minimized()
    signal zoomed()
    signal fulled()

    // ---- the documents --------------------------------------------------------------------------------------------------------------
    ListModel { id: tabs }
    readonly property alias tabs: tabs
    readonly property alias docs: docs
    property int tab: 0
    readonly property Doc doc: tabs.count > tab && docs.count > tab ? docs.itemAt(tab) : null // qmllint disable
    readonly property var folio: doc ? doc.folio : null
    readonly property var stage: doc ? doc.stage : null
    readonly property var bench: stage ? stage.bench : null
    readonly property bool pdf: folio !== null && folio.kind === "pdf"
    readonly property var picks: doc ? doc.picks : [] // leaves chosen in the side bar or on the contact sheet
    function pick(leaves) { if (doc) doc.picks = leaves }

    readonly property real above: frame.barHeight + (strip.visible ? strip.height : 0) + (marks.visible ? marks.height : 0)
    readonly property real below: reelBar.visible ? reelBar.height : 0
    property bool sideWanted: store.remembered("sidebar", "true") === "true"
    property bool sideAsked: false        // one page or picture alone needs no list of pages, unless somebody asks for it
    readonly property bool lone: folio !== null && folio.count === 1
    readonly property bool sidebar: lone ? sideAsked : sideWanted
    function showSide(on) { if (lone) sideAsked = on; else sideWanted = on }
    property string side: store.remembered("side", "pages")
    property bool marking: false
    property string panel: ""             // right: "", "info", "light", "colour"
    readonly property real aside: panel && width > 420 ? 276 : 0
    readonly property bool table: doc !== null && doc.table
    function setTable(on) { if (doc) { doc.table = on; if (on && cropping) crop = null; if (!on) rest() } }
    property real cell: Number(store.remembered("cell", "180")) // of the contact sheet
    onCellChanged: store.remember("cell", String(Math.round(cell)))
    property bool loupe: false
    property real power: 2
    property bool picking: false          // the pointer reads colours
    property bool reeling: true           // moving pictures move
    property Reel reel: null
    property var crop: null
    readonly property bool cropping: crop !== null
    property bool searching: false
    property string linked: ""
    property bool full: false

    property var prefs: Object.assign({ author: "", aloud: true, seconds: 5, reads: false, case: false, accents: false, words: false, two: false }, JSON.parse(store.remembered("prefs", "{}")))
    signal preferred(var prefs)
    function prefer(some) { prefs = Object.assign({}, prefs, some); store.remember("prefs", JSON.stringify(prefs)); preferred(prefs) }
    property var styles: JSON.parse(store.remembered("styles", "{}")) // how each tool was used last
    function styled(from) { if (from === bench) later.restart() }
    Timer { id: later; interval: 800; onTriggered: if (space.bench) { space.styles = space.bench.styles(); space.store.remember("styles", JSON.stringify(space.styles)) } }

    property int turn: 0                  // counts what the menus have to know about and cannot see
    readonly property var now: {
        turn
        const f = folio, b = bench, s = stage, d = doc, t = f ? f.facts : {}, l = f ? (f.version, f.leafFacts(f.currentLeaf)) : {}, any = f !== null, pdf_ = any && f.kind === "pdf"
        return { any: any, pdf: pdf_, picture: any && !pdf_, path: any ? f.path : "", count: any ? f.count : 0, current: any ? f.current : 0, tabs: tabs.count, picks: picks.length,
            dirty: any && f.dirty, undo: any ? f.undoName : "", redo: any ? f.redoName : "", original: any && (f.version, f.hasOriginal()), recents: prism.recents, canPaste: b ? b.mayPaste : clipboard.full,
            mayPrint: t.mayPrint !== false, mayCopy: t.mayCopy !== false, change: any && t.mayChange !== false, notes_: any && (t.mayNote !== false || t.mayChange !== false), locked: t.locked === true,
            chosen: b ? b.chosen : 0, kind: b ? b.kind : "", wordy: b ? ["text", "note", "speech", "stamp", "step"].indexOf(b.kind) >= 0 : false, marks: any && f.marksOf(f.currentLeaf).length > 0, text: b ? b.hasText : false, area: b ? b.area.leaf !== undefined : false, tool: b ? b.tool : "", measured: b ? b.measure.known === true : false,
            hits: any ? f.finder.count : 0, flowing: s ? s.flowing : false, two: s ? s.two : false, cover: s ? s.cover : false, fit: s ? s.fit : "", table: table, sidebar: sidebar, side: side, marking: marking, panel: panel, loupe: loupe, cropping: cropping, cropped: l.cropped === true, moving: l.moving === true, reeling: reeling, full: full,
            back: d ? d.backs.length > 0 : false, ahead: d ? d.aheads.length > 0 : false, bookmarks: d && pdf_ ? d.bookmarks() : [], marked: d && any ? d.marks.some(m => m.leaf === f.currentLeaf) : false, reads: any && prism.reads && f.canRead(f.currentLeaf) && t.mayCopy !== false }
    }
    readonly property var menus: Menus.all(now)
    QtObject { id: clipboard; readonly property bool full: idle.mayPaste }
    Bench { id: idle }                    // knows what is on the clipboard while there is no document
    function run(id) { if (id !== undefined) Deeds.run(space, id) }
    readonly property bool asks: questions.open || sheets.open
    function ordered(id) {                // from outside, or with a key while something else than the page has the keys
        const at = Window.activeFocusItem, writes = at !== null && at.cursorPosition !== undefined
        if (!asks && !show_.active && (!writes || Menus.harmless(id))) run(id)
    }
    Keys.onPressed: e => {
        const key = Menus.pressed(e), item = Menus.find(menus, key)
        if (item) { e.accepted = true; if (!item.off) run(item.id) }
        else if (cropping && (e.key === Qt.Key_Return || e.key === Qt.Key_Enter)) { e.accepted = true; doCrop() }
        else if (e.key === Qt.Key_Escape) { e.accepted = true; stepOut() }
    }
    function rest() { if (sheets.open) sheets.item.forceActiveFocus(); else if (pair.item) pair.item.forceActiveFocus(); else if (doc && doc.table) doc.forceActiveFocus(); else if (stage) stage.forceActiveFocus(); else forceActiveFocus() }
    function stepOut() {
        if (cropping) endCrop()
        else if (loupe) loupe = false
        else if (picking) picking = false
        else if (bench && (bench.busy || bench.chosen || bench.hasText || bench.area.leaf !== undefined || bench.tool)) bench.cancel()
        else if (searching) endSearch()
        else if (table) setTable(false)
        else if (full) fulled()
    }

    // ---- opening and closing -----------------------------------------------------------------------------------------------------------
    property var tickets: ({})            // which answers are for this window
    property int first: 0                 // of these files the one to look at
    property string wantedPath: ""
    function open(urls, at) {
        const list = urls.map(u => String(u)), rest = list.filter(p => !shown(p))
        if (at) wantedPath = at
        if (rest.length) { const t = prism.open(rest); tickets = Object.assign({}, tickets, { [t]: true }) }
    }
    readonly property var held: { const all = []; for (let i = 0; i < docs.count; ++i) if (docs.itemAt(i)) all.push(docs.itemAt(i).held); return all.filter(d => d.files.length) }
    // One document after the other, so that the tabs are in their old order.
    property var toCome: []
    property int awaited: -1
    property int wantedTab: -1
    function resume(all) { wantedTab = all.findIndex(d => d.here); toCome = all; next() }
    function next() {
        const d = toCome[0]
        if (!d) { if (wantedTab >= 0) tab = Math.max(0, Math.min(tabs.count - 1, wantedTab)); return }
        toCome = toCome.slice(1)
        if (d.pdf && prism.place(d.at).index !== d.index) prism.keepPlace(d.at, { index: d.index, y: 0 })
        if (!d.pdf) wantedPath = d.at
        awaited = prism.open(d.files)
        tickets = Object.assign({}, tickets, { [awaited]: true })
    }
    function shown(path) {                // already here: that tab comes forward
        const plain = path.startsWith("file://") ? decodeURIComponent(path.slice(7)) : path
        for (let i = 0; i < tabs.count; ++i) { const f = tabs.get(i).folio; if (f.kind === "pdf" && f.path === plain) { tab = i; return true } }
        return false
    }
    function add(folio) {
        if (!folio) return notice("There is no image on the clipboard.", "")
        tabs.append({ folio: folio })
        tab = tabs.count - 1
        if (wantedPath) { for (let i = 0; i < folio.count; ++i) if (folio.data(folio.index(i, 0), 265) === wantedPath) folio.current = i; wantedPath = "" }
        if (prefs.two && folio.kind === "pdf" && prism.place(folio.path).index === undefined) stage.two = true
        if (folio.facts.form) notice("This document is a form.", folio.facts.xfa ? "It uses XFA, so some parts may not work here." : "Click a field to fill it in.")
        Qt.callLater(rest)
    }
    function newPasted() { add(prism.pasted()) }
    function choose() { prism.chooser.open("Open", "all", true, urls => space.open(urls)) }
    Connections {
        target: space.prism
        function onOpened(ticket, folio) { if (space.tickets[ticket]) space.add(folio) }
        function onFinished(ticket) { if (ticket === space.awaited) space.next() }
        function onFailed(ticket, name, why) { if (space.tickets[ticket] || ticket === 0 && space.front) space.tell(name, why) }
        function onLocked(ticket, path, wrong) {
            if (!space.tickets[ticket]) return
            space.ask({ title: "“" + path.slice(path.lastIndexOf("/") + 1) + "” is protected", text: wrong ? "The password is incorrect." : "Enter the password to open it.", fields: [{ id: "word", label: "Password", secret: true }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Open", accent: true }] }, (b, v) => { if (b) { const t = space.prism.open([path], v.word); space.tickets = Object.assign({}, space.tickets, { [t]: true }) } })
        }
    }
    readonly property Look plain: Look { dark: space.look.dark; accent: space.look.accent; solid: true } // for buttons that lie on the content: glass needs something behind it
    property bool front: true             // answers that belong to no window in particular come up here
    Connections { target: space.prism.chooser; function onMissing() { if (space.front) space.tell("The file dialog is not available", "The desktop portal is not responding. You can open files from Vault or drag them into this window.") } }

    function keepTyped() {                // what is being written counts, also before one has left its field
        const at = Window.activeFocusItem
        if (at && typeof at.keep === "function") at.keep()
        if (lights.item) lights.item.keep()  // and so does a slider that has not come to rest
        if (bench) bench.endTyping(true)
    }
    // One after the other is asked for; only then something is closed.
    function settled(list, then) {
        keepTyped()
        const f = list.find(x => x.dirty)
        if (!f) return then()
        const i = tabAt(f), rest_ = list.filter(x => x !== f)
        if (i >= 0) tab = i
        toChanged(f)
        ask({ title: "Save the changes to “" + f.title + "”?", text: "Your changes will be lost if you don’t save them.", buttons: [{ id: "drop", label: "Don’t Save", danger: true }, { id: "", label: "Cancel" }, { id: "save", label: "Save", accent: true }] }, b => { if (b === "drop") settled(rest_, then); else if (b === "save") save(() => space.settled(list, then)) })
    }
    // Where every picture needs a name of its own the one that is shown is saved: that must be one that was changed.
    function toChanged(f) {
        const changed = i => f.data(f.index(i, 0), 263)
        if (f.kind === "pdf" || f.canSave() || changed(f.current)) return
        for (let i = 0; i < f.count; ++i) if (changed(i)) { f.current = i; return }
    }
    function tabAt(f) { for (let i = 0; i < tabs.count; ++i) if (tabs.get(i).folio === f) return i; return -1 }
    function all() { const l = []; for (let i = 0; i < tabs.count; ++i) l.push(tabs.get(i).folio); return l }
    function closeTab(i) {
        if (tabs.count < 2) return leave()
        const f = tabs.get(i).folio
        settled([f], () => drop(f))
    }
    function drop(f) {                    // its pages go first, then what holds them, then the document
        if (pair.item && (pair.item.folio === f || pair.item.other === f)) pair.end()
        docs.itemAt(tabAt(f)).stage.awake = false
        Qt.callLater(() => { const at = tabAt(f), here = tab; tabs.remove(at); tab = Math.max(0, Math.min(tabs.count - 1, at < here ? here - 1 : here)); Qt.callLater(() => prism.close(f)); rest() })
    }
    function leave() { settled(all(), () => { ready = true; closed() }) }
    property bool ready: false            // everything is settled: the window may go
    function sleep() { for (let i = 0; i < docs.count; ++i) docs.itemAt(i).stage.awake = false }

    property var afterSave: null
    function save(then) {
        const f = folio
        if (!f) return
        keepTyped()
        afterSave = then || null
        const write = () => { if (!f.path || !f.canSave()) saveAs(then); else f.save() }
        const seals = () => { if (f.hasSeals()) sure("Permanently remove redacted content?", "The text and images under the black boxes will be removed from the file. This can’t be undone after saving.", "Remove and Save", write); else write() }
        const signed = () => { if (f.facts.signed && f.dirty) sure("This document is signed.", "Saving your changes invalidates its signature. Save a copy to keep the signed file.", "Save Anyway", seals); else seals() }
        const changed = f.look()
        if (changed === "changed") sure("Another app changed the file.", "Saving replaces those changes.", "Replace", signed); else signed()
    }
    function saveAs(then) {
        const f = folio
        keepTyped()
        afterSave = then || null
        prism.chooser.save("Save As", prism.suggested(f, ending(f)), urls => f.saveAs(urls[0]))
    }
    function ending(f) { const m = /\.([a-z0-9]+)$/i.exec(f.title); return f.kind === "pdf" ? "pdf" : m && f.canSave() ? m[1] : "png" }
    function saved(f, path) { turn++; if (afterSave) { const then = afterSave; afterSave = null; then() } }
    function exported(paths) { notice(paths.length > 1 ? paths.length + " files exported." : "“" + paths[0].slice(paths[0].lastIndexOf("/") + 1) + "” exported.", "", "Show in Vault", () => prism.show(paths[0])) }
    function toBin() {
        const f = folio, path = f.path
        const go = () => { if (!prism.toBin(path)) return tell("The file could not be moved to the Trash", path); if (f.count > 1) f.remove([f.currentLeaf]); else drop(f); notice("Moved to the Trash.", "") }
        if (f.dirty) sure("Move to the Trash?", "This file has unsaved changes.", "Move to Trash", go); else go()
    }
    // What other programs do to the file is seen at once, also while one works in them.
    readonly property string watched: visible && folio !== null ? folio.path : ""
    onWatchedChanged: { if (folio) folio.watch(watched !== ""); if (watched) check() }
    onFolioChanged: if (folio && watched) folio.watch(true)
    function check() { if (!folio || !doc) return; const s = folio.look(); if (s !== doc.gone) { doc.gone = s; if (s) outside(s) } }
    Connections { target: space.watched ? space.folio : null; function onStirred() { space.check() } }
    property bool active: true            // the window has the keys
    onActiveChanged: if (active && watched) check()
    function outside(what) {
        const f = folio
        if (what === "gone") notice("The file was moved or deleted.", "Save it to keep what is on the screen.")
        else if (!f.dirty) { f.reload(); notice("The file changed and was reloaded.", "") }
        else notice("Another app changed the file.", "Your changes are kept.", "Reload", () => f.reload())
    }

    // ---- looking ----------------------------------------------------------------------------------------------------------------------
    function show(some) { for (const k in some) stage[k] = some[k]; setTable(false); store.remember("two", String(stage.two)) }
    function jump(i) { doc.leaveMark(); setTable(false); stage.goTo(i) }
    function leaveMark() { doc.leaveMark() }
    function back() { doc.travel(doc.backs, doc.aheads) }
    function ahead() { doc.travel(doc.aheads, doc.backs) }
    function bookmark(i) { if (pdf) doc.toggleMark(i) }
    function goTo() { ask({ title: "Go to Page", text: "1 to " + folio.count, fields: [{ id: "page", label: "Page", value: folio.labelOf(folio.current) }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Go", accent: true }] }, (b, v) => { if (!b) return; const i = folio.pageNamed(v.page); if (i >= 0) jump(i); else notice("There is no page “" + v.page + "”.", "") }) }
    function fitArea() { const f = bench.frame, leaf = bench.leaf || folio.currentLeaf, i = folio.indexOf(leaf), t = bench.hasText ? bench.textMarks(leaf) : [], a = bench.area, l = folio.leafFacts(leaf)
        let box = f.width !== undefined ? f : null
        if (!box && t.length) { const x = Math.min(...t.map(r => r.x)), y = Math.min(...t.map(r => r.y)); box = { x: x, y: y, width: Math.max(...t.map(r => r.x + r.width)) - x, height: Math.max(...t.map(r => r.y + r.height)) - y } }
        if (!box && a.points) { const xs = a.points.filter((p, k) => k % 2 === 0).map(v => v * l.wide), ys = a.points.filter((p, k) => k % 2).map(v => v * l.high); box = { x: Math.min(...xs), y: Math.min(...ys), width: Math.max(...xs) - Math.min(...xs), height: Math.max(...ys) - Math.min(...ys) } }
        if (!box || !(box.width > 0)) return
        const p = stage.plan.at[i], room = Math.min((stage.width - 60) / box.width, (stage.height - stage.above - stage.below - 60) / Math.max(1, box.height))
        stage.fit = ""
        stage.setZoom(Math.min(stage.most, room))
        const q = stage.plan.at[i]
        if (p && q) stage.glide.glideTo(q.x + (box.x + box.width / 2) * q.z - stage.width / 2, q.y + (box.y + box.height / 2) * q.z - (stage.above + stage.height - stage.below) / 2)
    }
    function toggleSide() { showSide(!sidebar) }
    onSideChanged: if (side !== "found") store.remember("side", side)
    function openLink(url) { ask({ title: "Open this link?", text: url, buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Open", accent: true }] }, b => { if (b) store.open(url) }) }
    function play() { if (reel) { reeling = true; reel.playing = !reel.playing } else reeling = !reeling }
    function slides() { show_.active = true }
    function compare() {
        const a = picks.length === 2 ? picks[0] : folio.currentLeaf
        let b = picks.length === 2 ? picks[1] : folio.leafAt(folio.current + 1 < folio.count ? folio.current + 1 : folio.current - 1), other = folio
        if (folio.count < 2) { other = tabs.get((tab + 1) % tabs.count).folio; b = other.currentLeaf }
        pair.setSource("CompareView.qml", { look: Qt.binding(() => space.look), space: space, folio: folio, leaf: a, other: other, against: b })
    }

    // ---- searching ----------------------------------------------------------------------------------------------------------------------
    property string sideBefore: ""
    function find(text) { if (!folio) return; if (!searching) sideBefore = side; searching = true; if (width > 700) { side = "found"; showSide(true) } if (bar) bar.find(text) }
    function search(text) { folio.finder.search(text.trim(), { case: prefs.case, accents: prefs.accents, words: prefs.words }) }
    function found(by) { folio.finder.step(by); hit() }
    function hit() { const p = folio.finder.place(); if (p.index !== undefined) stage.reveal(p.index, p) }
    function endSearch() { searching = false; if (bar) bar.leave(); if (folio) folio.finder.clear(); if (sideBefore) side = sideBefore; rest() }
    Connections { target: space.folio ? space.folio.finder : null; function onCurrentChanged() { if (space.searching) space.hit() } }

    // ---- working -------------------------------------------------------------------------------------------------------------------------
    function leaves() { return picks.length ? picks : [folio.currentLeaf] }
    function after() { return (picks.length ? Math.max(...picks.map(l => folio.indexOf(l))) : folio.current) + 1 }
    function take(id) {
        if (cropping) endCrop()
        setTable(false)
        const same = bench.tool === id
        if (["highlight", "underline", "strike", "redact"].indexOf(id) >= 0 && bench.hasText && !same) return bench.markText(id)
        loupe = false
        bench.tool = same ? "" : id
        if (bench.tool && bench.tool !== "hand") marking = true
        if (bench.tool === "redact") notice("Drag over text or an area to redact it.", "The content underneath is removed when you save.")
        if (["highlight", "underline", "strike"].indexOf(bench.tool) >= 0 && folio.canRead(folio.currentLeaf)) read()
        rest()
    }
    function copy() {
        if (bench.chosen || bench.hasText) { if (bench.hasText && folio.facts.mayCopy === false) return notice("This document does not allow copying.", ""); bench.copy() }
        else if (bench.area.leaf !== undefined) prism.copyArea(folio, bench.area)
        else if (space.reel && !space.reel.playing && space.reel.count > 1) Deeds.run(space, "copy-page")
        else if (now.picture) prism.copyPicture(folio, folio.currentLeaf)
        else notice("Nothing is selected.", "")
    }
    function paste() { const u = stage.unitAt(stage.spot.x, stage.spot.y, true), l = folio.leafFacts(folio.currentLeaf); if (u && stage.inside) bench.paste(u.leaf, u.x, u.y); else bench.paste(folio.currentLeaf, l.wide / 2, l.high / 2) }
    function calibrate() { ask({ title: "Set Scale", text: "Enter the real length of this line. All measurements in this document will use it.", fields: [{ id: "long", label: "Length", value: "1" }, { id: "unit", label: "Unit", value: "m" }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Set", accent: true }] }, (b, v) => { const n = Number(v.long.replace(",", ".")); if (b && n > 0 && v.unit.trim()) bench.calibrate(n, v.unit.trim().slice(0, 12)); else if (b) notice("Enter a number for the length.", "") }) }
    function redactWords() { ask({ title: "Find and Redact", text: "All matches are marked for redaction and permanently removed when you save.", tick: "Whole Words", fields: [{ id: "what", label: "Text", value: bench.text().trim() }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Redact", accent: true }] }, (b, v, whole) => { if (b && v.what.trim()) folio.redact(v.what.trim(), { words: whole }) }) }
    function read() { const l = picks.length ? picks : pdf ? folioLeaves() : [folio.currentLeaf]; folio.read(l, pdf) }
    function folioLeaves() { const all = []; for (let i = 0; i < folio.count; ++i) all.push(folio.leafAt(i)); return all }
    function wordsCame() { turn++ }
    function copyText() { const t = folio.textOf(pdf ? picks.length ? picks : folioLeaves() : [folio.currentLeaf]); if (t.trim()) { store.copy(t); notice("The text is on the clipboard.", "") } else if (now.reads) sure("No text has been recognized yet.", "Prism can recognize it on this computer.", "Recognize Text", read); else notice("There is no text to copy.", "") }

    function startCrop() { setTable(false); bench.tool = ""; bench.letGo(); loupe = false; const l = folio.leafFacts(folio.currentLeaf); stage.fitTo(pdf ? "fit" : "auto"); crop = Crop.whole(l.wide, l.high) }
    function endCrop() { crop = null; rest() }
    function doCrop() {
        const c = crop, l = folio.leafFacts(folio.currentLeaf), q = Crop.corners(c)
        crop = null
        if (pdf) folio.crop(leaves(), Qt.rect(c.x, c.y, c.w, c.h))
        else if (c.free || c.angle || c.w < l.wide - 0.5 || c.h < l.high - 0.5) folio.apply([folio.currentLeaf], "take", { corners: q.reduce((a, p) => a.concat([p.x / l.wide, p.y / l.high]), []) })
        rest()
    }
    function cropArea() {
        const a = bench.area, p = a.points
        if (!p) return withArea("cut", {})
        const xs = p.filter((v, i) => i % 2 === 0), ys = p.filter((v, i) => i % 2), x1 = Math.max(0, Math.min(...xs)), x2 = Math.min(1, Math.max(...xs)), y1 = Math.max(0, Math.min(...ys)), y2 = Math.min(1, Math.max(...ys))
        bench.setArea({})
        if (x2 > x1 && y2 > y1) folio.apply([folio.currentLeaf], "take", { corners: [x1, y1, x2, y1, x2, y2, x1, y2] })
    }
    function withArea(what, more) { const a = Object.assign({}, bench.area, more), leaf = a.leaf; if (leaf === undefined) return; delete a.leaf; bench.setArea({}); folio.apply([leaf], what, a) }
    function soft() { const l = folio.leafFacts(folio.currentLeaf); return Math.max(4, Math.round(Math.max(l.wide, l.high) / 60)) } // coarse enough that a face or a number is gone in every size
    function picked(colour, keeps, quiet) { if (colours.item && panel === "colour") colours.item.take(colour, keeps, quiet) }

    // ---- what is asked and told ---------------------------------------------------------------------------------------------------------
    function ask(question, then) { questions.put(question, (button, values, ticked) => { rest(); then(button, values, ticked) }) }
    function sure(title, text, label, act) { ask({ title: title, text: text, buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: label, accent: true }] }, b => { if (b) act(); else afterSave = null }) }
    function tell(title, text) { ask({ title: title, text: text, buttons: [{ id: "ok", label: "OK", accent: true }] }, () => {}) }
    function notice(title, text, label, act) { word.put(title, text || "", label || "", act || null) }
    function said(title, text) { if (/could not|cannot/.test(title)) tell(title, text); else notice(title, text) }
    function sheet(name, how) { keepTyped(); sheets.show(name, how || {}) }

    property var chosen: null
    function popup(items, x, y, then) {
        const p = over.mapFromItem(null, x, y)
        if (!items.length) return
        pop.open = false
        chosen = then
        menu.items = items
        menu.at = Qt.point(p.x, p.y)
        menu.open = true
    }
    function context(at, u, kind, link) {
        linked = link && link.url ? link.url : ""
        popup(Menus.here(now, kind, link), at.x, at.y, id => run(id.startsWith("tool:") && u ? putHere(id.slice(5), u) : id))
    }
    function putHere(kind, u) { bench.put(u.leaf, kind, Qt.rect(u.x, u.y, 0, 0)); return undefined }
    function style(kind, item) { const p = item.mapToItem(over, 0, item.height + 6); pop.show(kind, p.x, p.y) } // colours, widths, letters: see StylePop

    // ---- the window ------------------------------------------------------------------------------------------------------------------------
    Item {
        id: area
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: parent.bottom; rightMargin: space.aside }
        Repeater { id: docs; model: tabs; Doc { required property int index; anchors.fill: parent; look: space.look; space: space; visible: space.tab === index } }
        Welcome { visible: tabs.count === 0; anchors.fill: parent; look: space.look; space: space }
        Loader { id: pair; anchors.fill: parent; onLoaded: item.forceActiveFocus(); function end() { source = ""; space.rest() } }
        DropArea {
            anchors.fill: parent
            keys: ["text/uri-list"]
            onEntered: d => { if (!d.hasUrls || d.formats.indexOf("application/x-dynos-prism") >= 0) d.accepted = false }
            onDropped: d => { const u = d.urls.map(x => String(x)); d.acceptProposedAction(); if (space.folio && d.proposedAction === Qt.CopyAction && space.marking && u.length === 1) space.dropPicture(u[0], d.x, d.y); else space.open(u) }
            Rectangle { anchors { fill: parent; margins: 6; topMargin: space.above + 6 } visible: parent.containsDrag; color: Qt.alpha(space.look.accent, 0.08); radius: 12; border { width: 2; color: space.look.accent } }
        }
    }
    function dropPicture(url, x, y) { const u = stage.unitAt(x, y, true); if (u && /\.(png|jpe?g|webp|gif|bmp|tiff?|avif|heic|jxl|svg)$/i.test(url)) { idleImage.want(url, u) } else open([url]) }
    Image {                               // a picture that was let go on a page while it is marked up becomes a part of it
        id: idleImage
        property var u: null
        visible: false
        asynchronous: true
        sourceSize: Qt.size(2400, 0)
        function want(url, at) { u = at; source = ""; source = url }
        onStatusChanged: if (status === Image.Ready && u) { const at = u, b = space.bench; u = null; grabToImage(r => { b.place(at.leaf, r.image, at.x, at.y); source = "" }, Qt.size(implicitWidth, implicitHeight)) } else if (status === Image.Error) { u = null; space.notice("This image can’t be opened.", "") }
    }
    Rectangle { width: area.width; height: (marks.visible ? marks.y + marks.height : strip.y + strip.height); visible: marks.visible || strip.visible; color: space.look.dark ? "#1e1e20" : "#ffffff" } // the title and what is below it are one surface: no line of a page shows between them
    Tabs { id: strip; y: space.frame.barHeight; width: area.width; visible: tabs.count > 1; look: space.look; space: space }
    MarkBar { id: marks; y: space.frame.barHeight + (strip.visible ? strip.height : 0); width: area.width; visible: (space.marking || space.cropping) && space.folio !== null; look: space.look; space: space }
    ReelBar { id: reelBar; anchors { left: parent.left; bottom: parent.bottom } width: area.width; look: space.look; reel: space.reel; space: space; visible: space.reel !== null && space.reel.count > 1 && !space.table }
    Rectangle { anchors { top: parent.top; bottom: parent.bottom; right: parent.right } width: space.aside; visible: width > 0; color: space.look.dark ? "#1e1e20" : "#ffffff"; Rectangle { width: 1; height: parent.height; color: space.look.line } }
    Loader { anchors { top: parent.top; bottom: parent.bottom; right: parent.right } width: 276; active: space.panel === "info" && space.aside > 0 && space.folio !== null; sourceComponent: InfoPanel { look: space.look; space: space } }
    Loader { id: lights; anchors { top: parent.top; bottom: parent.bottom; right: parent.right } width: 276; active: space.panel === "light" && space.aside > 0 && space.folio !== null && !space.pdf; sourceComponent: LightPanel { look: space.look; space: space } }
    Loader { id: colours; anchors { top: parent.top; bottom: parent.bottom; right: parent.right } width: 276; active: space.panel === "colour" && space.aside > 0 && space.folio !== null; sourceComponent: ColourPanel { look: space.look; space: space } }
    onPanelChanged: picking = panel === "colour"

    Item {
        id: over
        parent: space.frame
        anchors.fill: parent
        z: 10
        readonly property bool glass: menu.there || pop.there || questions.there || sheets.there || word.visible || space.folio !== null && (space.folio.work.running || space.folio.reader.running)
        Binding { target: space.frame; property: "sheets"; value: over.glass }
        readonly property var sheetLook: space.frame.sheetLook
        Item {                            // in the middle of the page, but not a part of what the glass shows
            anchors { top: parent.top; bottom: parent.bottom; right: parent.right; rightMargin: space.aside }
            width: area.width
            Progress { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 16 + space.below + (word.visible ? word.height + 10 : 0) } look: over.sheetLook; works: space.folio ? [space.folio.work, space.folio.reader] : []; more: space.prism.opening }
            Notice { id: word; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 16 + space.below } look: over.sheetLook; inner: space.plain }
        }
        Shield { z: 4; anchors.fill: parent; visible: menu.open || pop.open; onTouched: { if (menu.open) menu.end(); pop.open = false } }
        StylePop { id: pop; z: 5; look: over.sheetLook; space: space }
        MenuSheet {
            id: menu
            z: 5
            property point at
            function end() { open = false; space.rest() }
            look: over.sheetLook
            most: over.height - 16
            width: implicitWidth
            height: implicitHeight
            x: Math.max(8, Math.min(over.width - width - 8, at.x))
            y: Math.max(8, Math.min(over.height - height - 8, at.y))
            leftwards: x + width + 160 > over.width
            onChosen: item => { const then = space.chosen; end(); if (then && item.id !== undefined) then(item.id) }
            onClosed: end()
        }
        Loader {                          // the larger questions: each comes when it is wanted, and goes
            id: sheets
            anchors.fill: parent
            readonly property bool open: item !== null && item.open
            readonly property bool there: item !== null && item.there
            readonly property var names: ({ export: "ExportSheet", resize: "ResizeSheet", prints: "PrintsSheet", lock: "LockSheet", split: "SplitSheet", print: "PrintSheet", sign: "SignSheet", details: "DetailsSheet", settings: "SettingsSheet", keys: "KeySheet" })
            function show(name, how) { setSource(names[name] + ".qml", name === "keys" ? { look: over.sheetLook, menus: space.menus } : Object.assign({ look: over.sheetLook, space: space }, how)); if (item) item.open = true }
            onThereChanged: if (!there && item && !item.open) Qt.callLater(() => { if (item && !item.open && !item.there) source = "" })
            onOpenChanged: if (!open) space.rest()
        }
        Ask { id: questions; look: over.sheetLook }
        Loader { id: show_; anchors.fill: parent; active: false; onLoaded: item.forceActiveFocus(); sourceComponent: SlideShow { look: space.look; space: space; onEnded: { show_.active = false; space.rest() } } }
    }
}
