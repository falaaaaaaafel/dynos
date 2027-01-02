pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "Deeds.js" as Deeds
import "Menus.js" as Menus

// The inside of a window of Vault: its tabs, what lies over them, and everything the menus and keys can do. Without the
// window itself, so that it can be drawn alone.
Item {
    id: space
    required property var look
    required property var vault
    required property var store           // remembered(name, otherwise), remember(name, value), copy(text): see Desk
    required property Item frame          // AppFrame
    property var bar: null                // Tools
    property string start: ""             // "": what the settings say
    property var picks: []                // chosen when the window opens
    property bool front: true             // questions about running jobs come up here
    property bool wantsLook: false        // at what is chosen, as soon as it is there
    signal newWindow(string location)
    signal settingsWanted()
    signal closed()
    signal minimized()
    signal zoomed()
    signal screened()                     // the whole screen, or no longer
    property bool filled: false
    signal aboutWanted(string path)       // a window that says everything about it
    function infoOf(paths) { paths.forEach(p => { if (p) aboutWanted(p) }) }
    signal changedFiles()

    readonly property var jobs: vault.jobs
    property int tab: 0
    readonly property alias tabs: tabs
    readonly property alias pages: pages
    readonly property alias hand: hand
    readonly property alias conversion: conversion
    readonly property var page: pages.count > tab ? pages.itemAt(tab) : null
    readonly property var pane: page ? page.pane : null
    function title(pane) {                // of its window and of its tab
        if (!pane || !pane.list) return ""
        const root = pane.location.startsWith("search:") ? vault.query(pane.location).root || "" : ""
        return root ? "Searching “" + (root === vault.home ? "Home" : root.slice(root.lastIndexOf("/") + 1) || "Computer") + "”" : pane.list.title
    }
    readonly property string location: pane ? pane.location : ""
    readonly property real above: frame.barHeight + (strip.visible ? strip.height : 0) + (filters.visible ? filters.height : 0)
    property bool sidebar: store.remembered("sidebar", "true") === "true"
    property bool inspector: store.remembered("preview", "false") === "true"
    onInspectorChanged: store.remember("preview", String(inspector))
    readonly property real aside: inspector ? 264 : 0
    readonly property bool narrow: width < 420 + aside
    property var usual: Object.assign({ view: "icons", size: 64, sort: "name", backwards: false, grouping: "", foldersFirst: true, hidden: false, columns: ["modified", "size", "kind"].map(c => ({ id: c, width: Menus.COLUMNS[c] })) }, JSON.parse(store.remembered("options", "{}")))
    // What the settings say. Vault has one mind: Main.qml gives a change to the other windows as well.
    property var prefs: Object.assign({ start: "", everywhere: false, ownViews: false, warns: true, inTabs: true, away: [], pathBar: false, statusBar: false }, JSON.parse(store.remembered("prefs", "{}")))
    signal preferred(var prefs)
    function prefer(some) { prefs = Object.assign({}, prefs, some); store.remember("prefs", JSON.stringify(prefs)); preferred(prefs) }
    function first() { const at = vault.home + "/" + prefs.start; return prefs.start.includes(":") ? prefs.start : prefs.start && vault.entry(at).folder ? at : vault.home }
    property int turn: 0                  // counts what happens to the listing
    function touch() { turn++ }
    property string expects: ""           // what we have asked for and name when it is there

    readonly property var now: {
        turn
        const l = pane ? pane.list : null, entries = l ? l.chosen() : [], o = pane ? pane.options : {}
        return { picks: l ? l.picks : 0, entries: entries, folder: l ? l.folder : "", trash: location === "trash:", search: location.startsWith("search:"), folders: entries.length > 0 && entries.every(e => e.folder), archives: entries.length > 0 && entries.every(e => vault.isArchive(e.mime)),
            converts: entries.length > 0 && entries.every(e => !e.folder) && vault.targets(entries.map(e => e.mime)).length > 0, canPaste: vault.canPaste, undo: jobs.undoText, redo: jobs.redoText, view: pane ? pane.view : "icons", sort: o.sort, backwards: o.backwards === true, grouping: o.grouping || "",
            foldersFirst: o.foldersFirst !== false, hidden: o.hidden === true, sidebar: sidebar, preview: inspector, pathBar: prefs.pathBar, statusBar: prefs.statusBar, full: filled, split: page ? page.split : false, tabs: tabs.count, back: pane ? pane.back.length > 0 : false, ahead: pane ? pane.ahead.length > 0 : false, up: location.startsWith("/") && location !== "/",
            formats: vault.formats(), templates: vault.templates(), colours: vault.colours(), terminal: vault.hasTerminal(), downloads: l !== null && l.folder !== "" && l.folder === vault.downloads(), tidies: vault.downloads() !== "", airdrop: vault.hasAirDrop(), prints: entries.length > 0 && entries.every(e => !e.folder) && vault.canPrint(entries.map(e => e.mime)) }
    }
    readonly property var menus: Menus.all(now)

    function run(id) { Deeds.run(space, id) }
    readonly property bool asks: questions.open || conversion.open || names.open || tidying.open || shortcuts.open
    function ordered(id) {                // from outside, or with a key while something else than the files has the keys
        const at = Window.activeFocusItem, writes = at !== null && at.cursorPosition !== undefined
        if (!asks && (!writes || Menus.harmless(id))) run(id)
    }
    // Every folder may have a view of its own; what is hidden and what comes first is the same everywhere.
    function views() { return JSON.parse(store.remembered("views", "{}")) }
    function common(o) { return { hidden: o.hidden === true, foldersFirst: o.foldersFirst !== false } }
    function viewOf(location) { return prefs.ownViews ? Object.assign({}, usual, views()[location], common(usual)) : null }
    function change(some) {
        const all = pane.options = Object.assign({}, pane.options, some), next = prefs.ownViews ? Object.assign({}, usual, common(all)) : all
        if (prefs.ownViews) {
            const known = views()
            delete known[location]        // the newest one at the end: the oldest go when there are too many
            known[location] = all
            Object.keys(known).slice(0, -300).forEach(old => delete known[old])
            store.remember("views", JSON.stringify(known))
        }
        usual = next
        store.remember("options", JSON.stringify(usual))
    }
    function newTab(location) { tabs.append({ start: location }); tab = tabs.count - 1 }
    readonly property var held: { const all = []; for (let i = 0; i < pages.count; ++i) if (pages.itemAt(i)) all.push(pages.itemAt(i).held()); return { tabs: all, tab: tab } }
    function resume(state) {              // the window has begun in the first of these tabs
        state.tabs.forEach((places, i) => { if (i) newTab(places[0]); if (places[1]) pages.itemAt(i).part(places[1]) })
        tab = Math.max(0, Math.min(tabs.count - 1, state.tab || 0))
    }
    function closeTab(i) { if (tabs.count < 2) return closed(); const here = tab; tabs.remove(i); tab = Math.max(0, Math.min(tabs.count - 1, i < here ? here - 1 : here)) }
    function create(verb, what, name) { expects = verb; jobs.start(verb, what, pane.list.folder, [name]) }
    function rename(path, name) { const why = vault.wrongName(name); if (why) tell([why]); else jobs.start("rename", [path], "", [name]) }
    function renameMany(paths) { names.ask(paths) }
    function convert(entries) { conversion.ask(entries) }
    function tidy() { tidying.ask() }
    function tag(name, paths, on) { jobs.start("tag", paths, "", [], on ? { add: name } : { drop: name }) }
    function apart(location) { if (prefs.inTabs) newTab(location); else newWindow(location) } // in a tab or a window of its own
    function open(entries, apart_) {      // apart_: ⌘ was held
        const folders = entries.filter(e => e.folder), files = entries.filter(e => !e.folder)
        if (pane.trash) return quickLook()
        if (apart_ && folders.length) folders.forEach(e => apart(e.path)); else if (folders.length === 1) pane.go(folders[0].path); else folders.slice(0, 20).forEach(e => newTab(e.path))
        if (files.length) vault.open(files.map(e => e.path))
    }
    function trash() {
        const list = pane.list, board = pane.board
        if (pane.trash) return run("delete")
        for (let i = 0; board && i < 60; ++i) {
            const at = board.seen.first + i, s = at <= board.seen.last && list.isPicked(at) ? board.slotOf(at) : null
            if (s) { const p = air.mapFromItem(s, board.lines ? 20 : (s.width - board.size) / 2, board.lines ? 3 : 6); air.drop(s.entry, p.x, p.y, board.size) }
        }
        jobs.start("trash", list.paths())
    }
    Connections {
        target: space.wantsLook && space.pane ? space.pane.list : null
        function onPicksChanged() { if (space.pane.list.picks) { space.wantsLook = false; Qt.callLater(space.quickLook) } }
    }
    function quickLook() {
        if (quick.open) return quick.hide()
        const list = pane.list, s = pane.board ? pane.board.slotOf(list.current) : null
        if (list.current < 0 || !list.picks) return
        const p = s ? quick.mapFromItem(s, s.width / 2, s.height / 2) : Qt.point(quick.width / 2, quick.height / 2)
        quick.show(Qt.rect(p.x - 30, p.y - 30, 60, 60))
    }

    // ---- searching -----------------------------------------------------------------------------------------------------------
    property string searchedFrom: ""      // where is searched
    property string began: ""            // where one is again when it is over
    property bool typing: false
    readonly property var query: location.startsWith("search:") ? vault.query(location) : { root: searchedFrom }
    function find() { if (!location.startsWith("search:")) { began = pane.list.folder || vault.home; searchedFrom = prefs.everywhere ? vault.home : began } if (bar) bar.find() }
    function search(some) {
        const within = location.startsWith("search:"), q = Object.assign({ root: searchedFrom || vault.home }, query, some)
        typing = true
        if (q.text.trim() || q.group || q.tag || q.after || q.least >= 0 || q.most >= 0) pane.go(vault.search(q), within)
        else if (within) pane.go(began || vault.home, true)
        typing = false
    }
    function endSearch() { if (bar) bar.leave(); if (location.startsWith("search:")) pane.go(began || vault.home, true); if (pane) pane.forceActiveFocus() }
    onLocationChanged: {
        if (typing || !bar) return
        if (location.startsWith("search:")) { began = searchedFrom = query.root; bar.show(query.text) } else bar.leave()
    }

    // ---- what is asked and told ----------------------------------------------------------------------------------------------
    function ask(question, then) { questions.put(question, (button, values, ticked) => { if (pane) pane.forceActiveFocus(); then(button, values, ticked) }) }
    function sure(title, text, label, act) { ask({ title: title, text: text, buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: label, accent: true }] }, b => { if (b) act() }) }
    function tell(troubles) { const some = troubles.slice(0, 5).join("\n"); ask({ title: troubles.length > 1 ? troubles.length + " things did not work" : "This did not work", text: some + (troubles.length > 5 ? "\nand " + (troubles.length - 5) + " more" : ""), buttons: [{ id: "ok", label: "OK", accent: true }] }, () => {}) }
    function settle(job) {                // something with this name is there already
        const q = job.question
        if (!q.name) return
        const end = q.folders ? [{ id: "skip", label: "Skip" }, { id: "replace", label: "Replace" }, { id: "merge", label: "Merge", accent: true }] : [{ id: "skip", label: "Skip" }, { id: "replace", label: "Replace" }, { id: "both", label: "Keep Both", accent: true }]
        ask({ title: "“" + q.name + "” is already in " + q.into, files: [{ entry: q.from, note: q.newer ? "New, and changed later" : "New" }, { entry: q.to, note: "Already there" }], tick: q.more ? "For all" : "", buttons: [{ id: "stop", label: "Stop" }].concat(end) }, (b, v, all) => job.answer(b || "stop", all))
    }
    Connections {
        target: space.jobs
        function onAsking(job) { if (space.front) space.settle(job) }
        function onTroubled(troubles) { if (space.front) space.tell(troubles) }
        function onFinished(made, into, verb) {
            space.changedFiles()
            const l = space.pane ? space.pane.list : null, first = made[0] || ""
            if (!space.front || !l || !first || l.folder !== (first.slice(0, first.lastIndexOf("/")) || "/")) return
            l.pickPaths(made)
            l.reload()                    // sooner than the watcher, which waits for more
            if (space.expects === verb) named.path = first
            space.expects = ""
        }
        function onChanged() { if (!space.jobs.busy) space.lasting = [] }
    }
    // What is new gets its name as soon as the listing has it.
    Timer { id: named; property string path: ""; property int tries: 0; interval: 60; repeat: true; running: path !== ""; onTriggered: { const l = space.pane.list, i = l.indexOf(path); if (i >= 0 && l.current === i) { space.pane.rename(); path = "" } else if (++tries > 40) path = ""; if (path === "") tries = 0 } }
    // Only what takes a while is shown.
    property var lasting: []
    Timer { interval: 600; repeat: true; running: space.jobs.busy; onTriggered: space.lasting = space.jobs.jobs.filter(j => !j.quick) }
    Connections {
        target: space.vault
        function onProblem(what) { if (space.front) space.tell([what]) }
    }
    Connections {
        target: space.vault.places
        function onOpened(path) { if (space.front) space.pane.go(path) }
        function onWantsPassword(uri) {
            if (space.front) space.ask({ title: "Sign In", text: uri, fields: [{ id: "user", label: "Name" }, { id: "password", label: "Password", secret: true }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Connect", accent: true }] }, (b, v) => { if (b) space.vault.places.connectTo(uri, v.user, v.password) })
        }
    }

    // ---- menus -----------------------------------------------------------------------------------------------------------------
    property var chosen: null
    function popup(items, x, y, then) {
        const p = over.mapFromItem(null, x, y)
        if (!items.length) return
        chosen = then
        menu.items = items
        menu.at = Qt.point(p.x, p.y)
        menu.open = true
    }
    function actions() { return now.picks ? Menus.chosen(now, now.picks && !now.folders ? vault.apps(now.entries[0].mime) : []) : Menus.space(now) }
    function orders() { return Menus.choice("group", Menus.GROUPS, now.grouping).concat([{ line: true }, { label: "Sort By", items: Menus.sorts(now) }]) }
    function onMenu(i, x, y) { popup(actions(), x, y, run) }
    function onHeadMenu(x, y) { popup(Menus.heads(pane.options.columns), x, y, run) }
    function onPlace(id, row) {
        if (id === "open") { if (row.location) run("go:" + row.location); else vault.places.open(row.id) }
        else if (id === "open-tab") newTab(row.location)
        else if (id === "eject") vault.places.eject(row.id)
        else if (id === "drop") vault.places.dropFavourite(row.location)
        else if (id === "forget") vault.places.forget(row.location)
        else run(id)
    }
    function showJobs(x, y) { const p = over.mapFromItem(null, x, y); activity.end = p.x; activity.y = p.y; activity.open = true }
    function showKeys() { shortcuts.open = true }

    Keys.onPressed: e => {
        const key = Menus.pressed(e), item = Menus.find(menus, key)
        if (item) { e.accepted = true; if (!item.off) run(item.id) }
        else if (key) return
        else if (e.key === Qt.Key_Space) { e.accepted = true; quickLook() }
        else if (e.key === Qt.Key_Escape) { e.accepted = true; if (quick.open) quick.hide(); else if (bar && bar.open) endSearch() }
        else if ((e.key === Qt.Key_Return || e.key === Qt.Key_Enter) && pane.list.picks) { e.accepted = true; run("rename") }
    }

    // ---- the window ----------------------------------------------------------------------------------------------------------------
    ListModel { id: tabs }
    Component.onCompleted: { tabs.append({ start: start || first() }); if (picks.length) pane.list.pickPaths(picks) }
    Item {
        id: area
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: foot.top; rightMargin: space.narrow ? 0 : space.aside }
        Repeater { id: pages; model: tabs; TabPage { required property int index; required property var model; anchors.fill: parent; look: space.look; space: space; visible: space.tab === index; start: model.start; options: space.usual } }
        PinchHandler { target: null; onActiveScaleChanged: if (space.pane.view === "icons") space.change({ size: Math.max(32, Math.min(256, Math.round(from * activeScale))) }); property real from: 64; onActiveChanged: if (active) from = space.pane.options.size }
    }
    Rectangle { anchors.fill: strip; visible: strip.visible; color: space.look.dark ? "#1e1e20" : "#ffffff" }
    Tabs { id: strip; y: space.frame.barHeight; width: area.width; visible: tabs.count > 1; look: space.look; space: space }
    FilterBar { id: filters; y: space.frame.barHeight + (strip.visible ? strip.height : 0); width: area.width; visible: space.bar !== null && space.bar.open; look: space.look; space: space; query: space.query }
    FootBar { id: foot; anchors { left: parent.left; right: area.right; bottom: parent.bottom } look: space.look; space: space; atLeft: !space.frame.sideShown; atRight: area.width === space.width }
    Loader { anchors { top: parent.top; bottom: parent.bottom; right: parent.right } width: 264; active: space.inspector; sourceComponent: Inspector { look: space.look; space: space } }

    // The hand asks what is below it, from the top down.
    property var sidebarItem: null
    function targetAt(x, y) {
        for (const part of [sidebarItem, strip, foot, area]) {
            if (!part || !part.visible) continue
            const p = part.mapFromItem(hand, x, y)
            if (p.x >= 0 && p.y >= 0 && p.x < part.width && p.y < part.height) return part === area ? page.target(p.x, p.y) : part.target(p.x, p.y)
        }
        return null
    }
    function dropped(target, paths, verb) {
        if (target.path === "trash:") jobs.start("trash", paths)
        else if (target.path.startsWith("tag:")) tag(target.path.slice(4), paths, true)
        else if (target.path === "favourites:") paths.filter(p => vault.entry(p).folder).forEach((p, i) => vault.places.addFavourite(p, target.at + i))
        else vault.take(paths, target.path, verb)
    }

    Item {
        id: over
        parent: space.frame
        anchors.fill: parent
        z: 10
        readonly property bool glass: menu.there || quick.there || questions.there || conversion.there || names.there || tidying.there || shortcuts.there || activity.visible
        Binding { target: space.frame; property: "sheets"; value: over.glass }
        readonly property var sheetLook: space.frame.sheetLook

        Falling { id: air; anchors.fill: parent; look: space.look; home: space.vault.home }
        QuickLook { id: quick; look: over.sheetLook; space: space }
        Shield { anchors.fill: parent; visible: menu.open || activity.open; onTouched: { menu.end(); activity.open = false } }
        JobList { id: activity; property real end: 0; property bool open: false; visible: open; x: Math.max(8, end - width); look: over.sheetLook; jobs: space.lasting }
        MenuSheet {
            id: menu
            property point at
            function end() { open = false; if (space.pane) space.pane.forceActiveFocus() }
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
        ConvertSheet { id: conversion; look: over.sheetLook; vault: space.vault; onStarted: (files, how) => space.jobs.start("convert", files, "", [], how); onOpenChanged: if (!open && space.pane) space.pane.forceActiveFocus() }
        RenameSheet { id: names; look: over.sheetLook; vault: space.vault; onStarted: (files, to) => space.jobs.start("rename", files, "", to); onOpenChanged: if (!open && space.pane) space.pane.forceActiveFocus() }
        TidySheet { id: tidying; look: over.sheetLook; vault: space.vault; onStarted: (verb, files, into, folders) => space.jobs.start(verb, files, into, folders); onOpenChanged: if (!open && space.pane) space.pane.forceActiveFocus() }
        KeySheet { id: shortcuts; look: over.sheetLook; menus: space.menus; onOpenChanged: if (!open && space.pane) space.pane.forceActiveFocus() }
        Ask { id: questions; look: over.sheetLook }
        Hand { id: hand; look: space.look; vault: space.vault; targetAt: space.targetAt; onDropped: (target, paths, verb) => space.dropped(target, paths, verb); onSprung: path => space.pane.go(path) }
    }
}
