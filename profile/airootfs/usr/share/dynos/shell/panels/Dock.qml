pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import "../dock"
import "../physics"
import "../dock/Folders.js" as Folders
import "../dock/Groups.js" as Groups
import "../dock/Marks.js" as Marks
import "../dock/OwnIcon.js" as OwnIcon
import "Under.js" as Under

// The Dock at its edge of the screen, its menus, and the sky over it: a second, empty panel in which an icon is drawn that
// is carried away from the Dock.
Scope {
    id: scope
    required property var desk
    readonly property var kept: desk.settings.kept
    readonly property var apps: desk.apps
    readonly property var compositor: desk.compositor
    readonly property string edge: kept.dockEdge
    // It grows, jumps, and carries a name. There is room for the largest Dock from the start: a panel that changes its size is seen
    // in the old picture at the new place first.
    readonly property real deep: 96 * 2 + 96 + 60
    Body { id: sized; size: 120; fine: 0.02; goal: scope.kept.dockSize }
    Body { id: hill; size: 120; fine: 0.002; goal: scope.kept.dockMagnified }
    readonly property alias view: dock
    readonly property rect glassAt: panel.screen ? Qt.rect(beside + dock.glass.x, panel.screen.height - panel.height + dock.glass.y, dock.glass.width, dock.glass.height) : Qt.rect(0, 0, 0, 0) // on the screen
    readonly property real beside: edge === "right" && panel.screen ? panel.screen.width - panel.width : 0 // the panel begins there, not at the left

    PanelWindow {
        id: panel
        screen: scope.desk.screen
        anchors { bottom: true; top: dock.upright; left: scope.edge !== "right"; right: scope.edge !== "left" }
        implicitHeight: scope.deep
        implicitWidth: dock.upright ? scope.deep + 160 : 0
        color: "transparent"
        Pulse {}
        exclusionMode: ExclusionMode.Normal
        exclusiveZone: scope.kept.dockHides ? 0 : Math.round(scope.kept.dockSize * 1.24 + 2 * dock.margin)
        onExclusiveZoneChanged: scope.compositor.measure()
        WlrLayershell.namespace: "dynos-dock"
        WlrLayershell.layer: WlrLayer.Top
        BackgroundEffect.blurRegion: GlassArea { pane: dock.glass }
        // Only the glass takes the pointer, or a strip at the edge that calls it back.
        mask: Region {
            Region { item: strip }
            Region { item: dock.shown ? touch : null }
        }
        Item {
            id: strip
            x: scope.edge === "right" ? parent.width - width : 0
            y: dock.upright ? 0 : parent.height - height
            width: dock.upright ? 3 : parent.width
            height: dock.upright ? parent.height : 3
        }
        Item { id: touch; x: dock.glass.x - 6; y: dock.glass.y - 6; width: dock.glass.width + 12; height: dock.glass.height + 12 }
        // Pictures of windows need to know how this screen is drawn, and learn it from the first window that asks. Mission Control
        // would have to be on the screen for that, and it comes only with its pictures.
        ScreencopyView { width: 0; height: 0 }
        HoverHandler { id: near }
        readonly property bool needed: near.hovered || previews.near || scope.desk.menus.owner === "dock"
        property bool stays: false
        onNeededChanged: if (needed) stays = true; else leave.restart()
        Timer { id: leave; interval: 500; onTriggered: panel.stays = panel.needed }

        DockView {
            id: dock
            anchors.fill: parent
            look: scope.desk.look
            items: scope.apps.dock
            base: sized.value
            magnified: hill.value
            sharp: Math.ceil(scope.kept.dockSize * scope.kept.dockMagnified / 32) * 64
            edge: scope.edge
            shown: !scope.kept.dockHides || panel.stays
            dims: scope.kept.dockDims
            sky: air
            skyAt: Qt.point(-scope.beside, height - air.height)
            onChosen: (id, button, modifiers) => scope.chosen(id, button, modifiers | Marks.keysAt(scope.compositor.held, scope.down))
            onMenuWanted: (id, place, hand) => scope.menu(id, place, hand)
            onSized: base => scope.kept.dockSize = base
            onOrdered: ids => { scope.kept.pinned = ids.filter(id => scope.kept.pinned.includes(id)); if (ids.some(Folders.pathOf)) scope.kept.dockFolders = Folders.order(scope.kept.dockFolders, ids) }
            onTakenOut: id => { if (Folders.pathOf(id)) scope.kept.dockFolders = Folders.remove(scope.kept.dockFolders, id); else { scope.kept.pinned = scope.kept.pinned.filter(p => p !== id); if (Groups.is(id)) scope.kept.dockGroups = Groups.clean(scope.kept.dockGroups).filter(g => g.id !== id) } }
            onFilesDropped: (id, urls) => scope.dropped(id, urls)
            onSprung: id => { scope.desk.mission.leave(); scope.apps.open(id) }
            onBusyChanged: if (!busy) scope.tellPlaces()
            hushed: previews.open || scope.stack.there || scope.desk.menus.owner === "dock"
            onPointed: id => previews.point(id)
            onPressedChanged: if (pressed) { scope.down = Date.now(); previews.close() }
            wheels: scope.kept.dockWheel
            onTurned: (id, steps) => { previews.close(); const mine = scope.apps.windowsOf(id), entry = scope.apps.entryOf(id)
                loud.turn({ id: id, pids: mine.map(w => w.pid), names: [id, scope.apps.nameOf(id), entry && entry.command[0], ...mine.map(w => w.class)] }, steps) }
        }
    }
    PanelWindow {
        id: sky
        screen: scope.desk.screen
        anchors { top: true; bottom: true; left: true; right: true }
        visible: dock.carried !== null
        color: "transparent"
        Pulse {}
        exclusionMode: ExclusionMode.Ignore
        mask: Region { }
        WlrLayershell.namespace: "dynos-sky"
        WlrLayershell.layer: WlrLayer.Overlay
        Item { id: air; width: panel.screen ? panel.screen.width : 0; height: panel.screen ? panel.screen.height : 0 }
    }

    Previews {
        id: previews
        blocked: !!scope.stack.showing
        desk: scope.desk
        iconAt: id => { const tile = dock.tileOf(id); return tile ? scope.place(tile) : null }
        clear: dock.margin + dock.room + Math.max(scope.kept.dockSize * scope.kept.dockMagnified, dock.base + dock.room) + 10
        onWantedAll: id => scope.desk.mission.open("app", id)
    }
    AppVolume { id: loud; onSaid: (id, text) => dock.word = { id: id, text: text } }

    function menuAt(x, y) { return dock.shown && Under.open(dock, x - beside, y - panel.screen.height + panel.height) } // on the screen
    function chosen(id, button, modifiers) {
        const files = "dynos-vault"
        desk.mission.leave()
        if (id === "apps") return desk.act.apps()
        if (id === "trash") return apps.run([files, "trash:///"])
        if (id === "downloads") return modifiers & Qt.ControlModifier ? stack.openFolder() : toggleStack()
        if (Folders.pathOf(id)) return modifiers & Qt.ControlModifier ? stack.start("dynos-vault", Folders.pathOf(id)) : openOwn(id)
        if (id.startsWith("0x")) return compositor.raise(id)
        if (Groups.is(id)) return openGroup(id)
        if (button === Qt.MiddleButton) return apps.launch(id)
        if (modifiers & Qt.AltModifier) apps.hideOthers(id)
        const since = Date.now() - (pressed.id === id ? pressed.at : 0)
        pressed = { id: id, at: Date.now() }
        if (Marks.putsAway(kept.dockClickMinimizes, apps.front === id, !modifiers, since)) return apps.hide(id, true)
        apps.open(id)
    }
    property real down: 0                 // when the button went down
    property var pressed: ({ id: "", at: 0 }) // the app that was clicked last, and when
    function menu(id, place, hand) {
        const at = panel.screen, above = at.height - panel.height, x = beside + place.x + place.width / 2, y = above + place.y - 8
        desk.menus.screen = at
        desk.menus.show("dock", items(id), { x: x, y: y, up: true, centred: true, hand: hand ? { x: beside + hand.x, y: above + hand.y } : { x: x, y: above + place.y + place.height / 2 } }) // by a key: out of the icon
    }
    function items(id) {
        const line = { line: true }
        if (id.startsWith("line")) return [
            { label: "Turn Magnification " + (kept.dockMagnified > 1 ? "Off" : "On"), run: () => kept.dockMagnified = kept.dockMagnified > 1 ? 1 : 1.55 },
            { label: "Turn Hiding " + (kept.dockHides ? "Off" : "On"), run: () => kept.dockHides = !kept.dockHides },
            { label: "Show Recent Apps", checked: kept.dockRecents || undefined, run: () => kept.dockRecents = !kept.dockRecents }, line,
            { label: "Minimize Using", items: [["Genie", "genie"], ["Scale", "scale"]].map(e => ({ label: e[0], checked: kept.minimizeEffect === e[1] || undefined, run: () => kept.minimizeEffect = e[1] })) },
            { label: "Minimize Windows into App Icon", checked: kept.minimizeIntoApp || undefined, run: () => kept.minimizeIntoApp = !kept.minimizeIntoApp }, line,
            { label: "Add Folder", items: Folders.usual(desk.settings.home).map(f => ({ label: f.name, checked: Folders.find(kept.dockFolders, Folders.idOf(f.path)) !== null || undefined, run: () => addFolder(f.path) })) }, line,
            { label: "Dock Settings…", run: () => desk.act.settings("dock") }]
        if (id === "trash") return [{ label: "Open", run: () => chosen(id, 1, 0) }, { label: "Empty Trash…", run: () => desk.act.ask("empty the Trash") }]
        if (id === "apps") return [{ label: "Open", run: () => desk.act.apps() }]
        const choice = (key, all) => all.map(e => ({ label: e[0], checked: kept[key] === e[1] || undefined, run: () => kept[key] = e[1] }))
        if (id === "downloads") return [
            { label: "Sort By", items: choice("downloadsSort", [["Date Added", "added"], ["Name", "name"], ["Kind", "kind"]]) },
            { label: "View As", items: choice("downloadsView", [["Automatic", "auto"], ["Fan", "fan"], ["Grid", "grid"], ["List", "list"]]) }, line,
            { label: "Open “Downloads”", run: () => stack.openFolder() }]
        const own = Folders.find(kept.dockFolders, id)
        if (own) {
            const each = (key, all) => all.map(e => ({ label: e[0], checked: own[key] === e[1] || undefined, run: () => kept.dockFolders = Folders.change(kept.dockFolders, id, key, e[1]) }))
            return [{ label: "Sort By", items: each("sort", [["Date Added", "added"], ["Name", "name"], ["Kind", "kind"]]) },
                { label: "View As", items: each("view", [["Automatic", "auto"], ["Fan", "fan"], ["Grid", "grid"], ["List", "list"]]) }, line,
                { label: "Open “" + Folders.nameOf(own.path, desk.settings.home) + "”", run: () => stack.start("dynos-vault", own.path) },
                { label: "Remove from Dock", run: () => kept.dockFolders = Folders.remove(kept.dockFolders, id) }]
        }
        if (id.startsWith("0x")) return [{ label: "Open", run: () => compositor.raise(id) }, { label: "Close", run: () => compositor.close(id) }]
        const group = Groups.find(kept.dockGroups, id)
        if (group) return group.apps.map(a => ({ label: apps.nameOf(a), checked: apps.running.includes(a) || undefined, run: () => apps.open(a) })).concat([line,
            { label: "Take Out of Group", items: group.apps.map(a => ({ label: apps.nameOf(a), run: () => regroup(Groups.take(kept.dockGroups, [...kept.pinned], id, a)) })) },
            { label: "Ungroup", run: () => regroup(Groups.open(kept.dockGroups, [...kept.pinned], id)) }],
            apps.windowsOf(id).length ? [line, { label: "Hide", run: () => group.apps.forEach(a => apps.hide(a)) }, { label: "Quit All", run: () => apps.quit(id) }] : [])
        const entry = apps.entryOf(id), windows = apps.windowsOf(id), pinned = kept.pinned.includes(id), its = Groups.of(kept.dockGroups, id), actions = entry ? [...entry.actions].map(a => ({ name: a.name, command: [...a.command], folder: entry.workingDirectory })) : [] // the entry may be gone before one is chosen
        return windows.map(w => ({ label: w.title || apps.nameOf(id), glyph: compositor.minimized.includes(w.address) ? "arrow-down-to-line" : undefined, checked: w.address === compositor.active || undefined, run: () => compositor.raise(w.address) }))
            .concat(windows.length ? [line] : [], actions.map(a => ({ label: a.name, run: () => apps.run(a.command, a.folder) })), actions.length ? [line] : [],
            [{ label: "Options", items: [{ label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : kept.pinned.concat([id]) }]
                .concat(its ? [{ label: "Take Out of Group", run: () => regroup(Groups.take(kept.dockGroups, [...kept.pinned], its.id, id)) }] : entry ? [{ label: "Group With", items: groupable(id) }] : [])
                .concat(entry ? [{ label: "Icon", items: [{ label: "Use Copied Picture", run: () => chooser.choose(id) }, { label: "Original Icon", off: !apps.ownOf(id), run: () => ownIcon(id, "") }] }] : []) }], [line],
            windows.length ? [{ label: "Show All Windows", run: () => desk.mission.open("app", id) }, { label: "Hide", run: () => apps.hide(id), option: { label: "Hide Others", run: () => apps.hideOthers(id) } },
                { label: "Quit", run: () => apps.quit(id), option: { label: "Force Quit", run: () => apps.end(id) } }] : [{ label: "Open", run: () => apps.launch(id) }])
    }
    // A picture that was copied becomes the icon: the shell has no window to choose files with, and needs none for this.
    Process {
        id: chooser
        property string id_: ""
        function choose(id) { if (running) return; id_ = id; command = ["timeout", "45", "/usr/local/lib/dynos/own-icon", id]; running = true }
        stdout: StdioCollector { id: made }
        onExited: code => {
            const file = made.text.trim(), words = OwnIcon.words(code)
            if (code === 0 && OwnIcon.of({ x: file }, "x", scope.apps.icons)) scope.ownIcon(id_, file)
            else Quickshell.execDetached(["notify-send", "-a", "Dock", "-i", "image-x-generic", "-h", "boolean:transient:true", words[0], words[1]])
        }
    }
    function ownIcon(id, file) {
        const old = OwnIcon.of(kept.dockIcons, id, apps.icons)
        kept.dockIcons = OwnIcon.set(kept.dockIcons, id, file)
        if (old && old !== file) Quickshell.execDetached(["rm", "-f", "--", old]) // the copy that own-icon made, never a picture of the owner
    }
    // With a group that is there, or with one other app, and then they are one.
    function groupable(id) {
        const pinned = [...kept.pinned], groups = Groups.clean(kept.dockGroups).filter(g => pinned.includes(g.id))
        return groups.map(g => ({ label: Groups.nameOf(g.apps.map(apps.nameOf)), glyph: "layout-grid", run: () => regroup(Groups.put(kept.dockGroups, pinned, g.id, id)) })).concat(groups.length ? [{ line: true }] : [],
            pinned.filter(p => p !== id && !Groups.is(p) && apps.entryOf(p)).map(p => ({ label: apps.nameOf(p), run: () => regroup(Groups.make(kept.dockGroups, pinned, p, id, Date.now())) })))
    }
    function regroup(now) { kept.dockGroups = now.groups; kept.pinned = now.pinned }
    function openGroup(id) {
        const group = Groups.find(kept.dockGroups, id), tile = dock.tileOf(id)
        if (group && tile) stack.toggle(place(tile), { id: id, title: Groups.nameOf(group.apps.map(apps.nameOf)), view: "grid", apps: group.apps.map(a => ({ name: apps.nameOf(a), path: a, url: "", app: true, folder: false, time: 0, group: "app", picture: String(apps.iconOf(a)), plate: !apps.ours(a) })) })
    }
    function dropped(id, urls) {
        const files = urls.map(u => decodeURIComponent(String(u).replace(/^file:\/\//, "")))
        // Vault does it, so Command Z takes it back. A disk is not thrown away, it is ejected.
        if (id === "trash") desk.lying.act("trash", files.map(f => desk.lying.files.find(d => d.disk && d.path === f.replace(/\/$/, "")) || { path: f }))
        else if (id.startsWith("line")) files.forEach(addFolder)
        else if (Folders.pathOf(id)) desk.lying.take(files, Folders.pathOf(id))
        else if (id === "downloads") desk.lying.take(files, desk.settings.home + "/Downloads")
        else { const entry = apps.entryOf(id); if (entry) apps.run(["gtk-launch", entry.id, ...files]) }
    }

    readonly property alias stack: stack
    function toggleStack() { stack.toggle(place(dock.tileOf("downloads"))) }
    function openOwn(id) {
        const own = Folders.find(kept.dockFolders, id), tile = dock.tileOf(id)
        if (own && tile) stack.toggle(place(tile), { id: id, title: Folders.nameOf(own.path, desk.settings.home), folder: own.path, view: own.view, sort: own.sort })
    }
    // Only what is a folder: a file that was let go of there stays where it was.
    property var wanted: []
    function addFolder(path) { wanted = wanted.concat([path]); looking.next() }
    Process {
        id: looking
        function next() { if (!running && scope.wanted.length) { command = ["timeout", "3", "test", "-d", scope.wanted[0]]; running = true } }
        onExited: code => {
            if (code === 0) scope.kept.dockFolders = Folders.add(scope.kept.dockFolders, scope.wanted[0])
            scope.wanted = scope.wanted.slice(1)
            Qt.callLater(next)
        }
    }
    Stack { id: stack; desk: scope.desk; onLanded: dock.land("downloads"); onAppChosen: id => scope.apps.open(id); onAppMenu: (id, x, y) => { scope.desk.menus.screen = panel.screen; scope.desk.menus.show("stack", scope.items(id), { x: x, y: y }) } }
    function place(tile) { return Qt.rect(beside + tile.x, panel.screen.height - panel.height + tile.y, tile.width, tile.height) } // on the screen

    // Where a window goes that is put away: into the icon of its app, or beside the Trash, where its picture will lie.
    function homeOf(address) {
        const window = kept.minimizeIntoApp ? compositor.windows.find(w => w.address === address) : null
        return window ? apps.placeOf(apps.idOf(window)) : address
    }
    function tellPlaces() {
        const at = panel.screen
        if (!at) return
        const out = []
        for (const name of ["default"].concat(compositor.windows.map(w => w.address))) {
            const tile = dock.tileOf(name === "default" ? "downloads" : homeOf(name))
            if (!tile) continue
            const box = [at.x + beside + tile.x, at.y + at.height - panel.height + tile.y, tile.width, tile.height].map(Math.round).join(" ")
            out.push(name + " " + box)
        }
        const text = out.join("; ")
        if (text !== scope.told) { scope.told = text; compositor.tell("places " + text) }
    }
    property string told: ""
    readonly property string windows: compositor.windows.map(w => w.address).join() + kept.minimizeIntoApp
    onWindowsChanged: if (!dock.busy) Qt.callLater(tellPlaces)      // a second window of an app that is there does not move the Dock
    Connections {
        target: scope.compositor
        function onSaid(what, about) { if (what === "minimized") Qt.callLater(() => dock.land(scope.homeOf(about))) }
    }
}
