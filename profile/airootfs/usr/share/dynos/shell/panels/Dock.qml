pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Wayland
import "../dock"
import "../physics"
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
        readonly property bool needed: near.hovered || scope.desk.menus.owner === "dock"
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
            sky: air
            skyAt: Qt.point(-scope.beside, height - air.height)
            onChosen: (id, button, modifiers) => scope.chosen(id, button, modifiers)
            onMenuWanted: (id, place, hand) => scope.menu(id, place, hand)
            onSized: base => scope.kept.dockSize = base
            onOrdered: ids => scope.kept.pinned = ids.filter(id => scope.kept.pinned.includes(id))
            onTakenOut: id => scope.kept.pinned = scope.kept.pinned.filter(p => p !== id)
            onFilesDropped: (id, urls) => scope.dropped(id, urls)
            onBusyChanged: if (!busy) scope.tellPlaces()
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

    function menuAt(x, y) { return dock.shown && Under.open(dock, x - beside, y - panel.screen.height + panel.height) } // on the screen
    function chosen(id, button, modifiers) {
        const files = "dynos-vault"
        desk.mission.leave()
        if (id === "apps") return desk.act.apps()
        if (id === "trash") return apps.run([files, "trash:///"])
        if (id === "downloads") return modifiers & Qt.ControlModifier ? stack.openFolder() : toggleStack()
        if (id.startsWith("0x")) return compositor.raise(id)
        if (button === Qt.MiddleButton) return apps.launch(id)
        if (modifiers & Qt.AltModifier) for (const other of apps.running) if (other !== id) apps.hide(other)
        apps.open(id)
    }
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
            { label: "Dock Settings…", run: () => desk.act.settings("desktop") }]
        if (id === "trash") return [{ label: "Open", run: () => chosen(id, 1, 0) }, { label: "Empty Trash…", run: () => desk.act.ask("empty the Trash") }]
        if (id === "apps") return [{ label: "Open", run: () => desk.act.apps() }]
        const choice = (key, all) => all.map(e => ({ label: e[0], checked: kept[key] === e[1] || undefined, run: () => kept[key] = e[1] }))
        if (id === "downloads") return [
            { label: "Sort By", items: choice("downloadsSort", [["Date Added", "added"], ["Name", "name"], ["Kind", "kind"]]) },
            { label: "View As", items: choice("downloadsView", [["Automatic", "auto"], ["Fan", "fan"], ["Grid", "grid"], ["List", "list"]]) }, line,
            { label: "Open “Downloads”", run: () => stack.openFolder() }]
        if (id.startsWith("0x")) return [{ label: "Open", run: () => compositor.raise(id) }, { label: "Close", run: () => compositor.close(id) }]
        const entry = apps.entryOf(id), windows = apps.windowsOf(id), pinned = kept.pinned.includes(id), actions = entry ? [...entry.actions].map(a => ({ name: a.name, command: [...a.command], folder: entry.workingDirectory })) : [] // the entry may be gone before one is chosen
        return windows.map(w => ({ label: w.title || apps.nameOf(id), glyph: compositor.minimized.includes(w.address) ? "arrow-down-to-line" : undefined, checked: w.address === compositor.active || undefined, run: () => compositor.raise(w.address) }))
            .concat(windows.length ? [line] : [], actions.map(a => ({ label: a.name, run: () => apps.run(a.command, a.folder) })), actions.length ? [line] : [],
            [{ label: "Options", items: [{ label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : kept.pinned.concat([id]) }] }], [line],
            windows.length ? [{ label: "Show All Windows", run: () => desk.mission.open("app", id) }, { label: "Hide", run: () => apps.hide(id) }, { label: "Quit", run: () => apps.quit(id) }] : [{ label: "Open", run: () => apps.launch(id) }])
    }
    function dropped(id, urls) {
        const files = urls.map(u => decodeURIComponent(String(u).replace(/^file:\/\//, "")))
        // Vault does it, so Command Z takes it back. A disk is not thrown away, it is ejected.
        if (id === "trash") desk.lying.act("trash", files.map(f => desk.lying.files.find(d => d.disk && d.path === f.replace(/\/$/, "")) || { path: f }))
        else if (id === "downloads") desk.lying.take(files, desk.settings.home + "/Downloads")
        else { const entry = apps.entryOf(id); if (entry) apps.run(["gtk-launch", entry.id, ...files]) }
    }

    readonly property alias stack: stack
    function toggleStack() { stack.toggle(place(dock.tileOf("downloads"))) }
    Stack { id: stack; desk: scope.desk; onLanded: dock.land("downloads") }
    function place(tile) { return Qt.rect(beside + tile.x, panel.screen.height - panel.height + tile.y, tile.width, tile.height) } // on the screen

    // Where a window goes that is put away: into the icon of its app, or beside the Trash, where its picture will lie.
    function homeOf(address) {
        const window = kept.minimizeIntoApp ? compositor.windows.find(w => w.address === address) : null
        return window ? apps.idOf(window) : address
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
