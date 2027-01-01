//@ pragma UseQApplication
//@ pragma IconTheme Papirus
//@ pragma Env QS_NO_RELOAD_POPUP=1
import QtQuick
import Quickshell
import Quickshell.Io
import "desktop"
import "menus/Menus.js" as Menus
import "look"
import "panels"
import "physics/Newton.js" as Newton

// The desktop of dynOS: Dock, Mission Control, ⌘Tab, the menus of apps and its questions. DynoShell runs beside it and brings
// the island, which shows those menus too, Control Center, notifications, the wallpaper and the settings.
ShellRoot {
    id: os
    readonly property alias compositor: wm
    readonly property alias settings: prefs
    readonly property alias apps: catalogue
    readonly property alias menus: sheets
    readonly property alias mission: overview
    readonly property alias look: theme
    readonly property alias lying: files
    readonly property alias reopen: back
    readonly property alias ground: below.view
    readonly property alias plain: flat   // for what lies on a pane that has the glass already
    readonly property var screen: Quickshell.screens.find(s => wm.monitor && s.name === wm.monitor.name) || Quickshell.screens[0]

    Compositor { id: wm }
    Settings { id: prefs }
    Apps { id: catalogue; compositor: wm; settings: prefs; badges: said.badges }
    Sounds { id: sounds; settings: prefs }
    DesktopFiles { id: files; desk: os }
    Badges { id: said; onUrgent: id => dock.view.jump(id) }
    AppMenus { id: handed; compositor: wm }
    Reopen { id: back; desk: os }
    Rest { compositor: wm }
    Look { id: theme; dark: prefs.dark; accent: prefs.kept.accent; solid: prefs.kept.solid; bend: prefs.kept.bend }
    Look { id: flat; dark: theme.dark; accent: theme.accent; solid: true }

    Menus { id: sheets; look: theme; screen: os.screen; onAgain: (x, y) => os.menuAt(x, y) }
    // To what is open, or else the Dock, or else the desktop where no window and nothing of the island is over it.
    function menuAt(x, y) {
        if (horizon.open) horizon.menuAt(x, y)
        else if (dock.stack.showing) dock.stack.menuAt(x, y)
        else if (!dock.menuAt(x, y) && ["", "desktop"].includes(overview.showing) && y >= below.taken[1])
            wm.bare(x + screen.x, y + screen.y, () => below.menuAt(x, y))
    }
    MenuServer {
        id: served
        menus: Menus.join(Menus.of({ id: catalogue.active, name: catalogue.nameOf(catalogue.active), windows: catalogue.windowsOf(catalogue.active), active: wm.window ? wm.active : "",
            minimized: wm.minimized, full: !!wm.window && wm.window.fullscreen > 0 }, os.act), wm.window ? handed.titlesOf(wm.active) : null)
        system: () => Menus.system(os.act)
        load: (menu, done) => handed.items(menu.entry, menu, done)
    }
    Ground { id: below; desk: os }
    Dock { id: dock; desk: os }
    Mission { id: overview; desk: os }
    readonly property rect dockAt: dock.glassAt
    Switcher { id: switcher; desk: os }
    Horizon { id: horizon; desk: os }
    Corners { desk: os }
    Questions { id: questions; desk: os }
    AirDrop { id: airdrop; desk: os; name: "dynos-airdrop" }
    Permission { desk: os }
    Share { id: sharing; desk: os }

    // The compositor draws the glass and moves the windows: it gets the same look and the same physics.
    readonly property string worldly: JSON.stringify([theme.dark, theme.solid, prefs.kept.clearness, prefs.kept.bend, prefs.kept.blur, prefs.kept.gravity, prefs.kept.friction, prefs.kept.amount, prefs.kept.tempo, prefs.kept.minimizeEffect, prefs.kept.edgeTiling])
    onWorldlyChanged: inform()
    Component.onCompleted: { Quickshell.watchFiles = false; inform() }     // an update changes these files: it is for the next login
    function inform() {
        const k = prefs.kept, shade = theme.dark ? "dark" : "light", clear = Math.max(0, Math.min(1, k.clearness)), edge = " 1 " + Math.max(0.01, Math.min(1, k.bend)) + " " + Math.max(0, Math.min(1, k.blur)) // at a bend of 0 there would be no edge at all
        Object.assign(Newton.world, { gravity: k.gravity, friction: k.friction, amount: k.amount, tempo: k.tempo })
        for (const what of ["gravity", "friction", "amount", "tempo"]) wm.tell("physics " + what + " " + k[what])
        hurry(k.tempo)
        wm.tell("effect " + k.minimizeEffect + " 0")
        wm.tell("edges " + (k.edgeTiling ? "on" : "off"))
        wm.tell("glass default " + shade + " " + clear + " 7" + edge)
        // Nothing is read on the Dock itself, so in the light it may be clear. In the dark it is dark, whatever picture is below.
        wm.tell("glass dynos-dock " + shade + " " + (theme.dark ? 0.6 * clear + " 9.5" : Math.min(1, clear + 0.05) + " 1") + edge)
        wm.tell("glass dynos-switcher " + shade + " " + clear + " 4.5" + edge)
    }

    // The movements that the compositor takes from hyprland.lua: a desktop on its spring (dynos/Spaces.hpp), and how long a window fades.
    function hurry(tempo) {
        const w = 22 * tempo, light = Number((1.6 / tempo).toFixed(2))
        wm.lua(`hl.curve("spaces", { type = "spring", mass = 1, stiffness = ${w * w}, damping = ${2 * w} }) `
            + `hl.animation({ leaf = "windowsOut", enabled = true, speed = ${light}, bezier = "light", style = "popin 92%" }) `
            + `hl.animation({ leaf = "fade", enabled = true, speed = ${light}, bezier = "light" })`)
    }
    Connections { target: wm; function onReloaded() { os.hurry(prefs.kept.tempo) } }

    function dynoshell(...words) { Quickshell.execDetached(["qs", "-c", "dynoshell", "ipc", "call", ...words]) }
    function island(what) { dynoshell("island", "toggle", what) }
    readonly property var act: ({
        press: shortcut => wm.press(shortcut),
        start: (...command) => catalogue.run(command),
        ask: what => questions.ask(what),
        sure: about => questions.sure(about),
        about: () => questions.about(),
        aboutApp: id => { const e = catalogue.entryOf(id); os.dynoshell("island", "close"); Quickshell.execDetached(["notify-send", "-a", catalogue.nameOf(id), "-h", "string:desktop-entry:" + id, catalogue.nameOf(id), e && e.comment || ""]) },
        settings: page => page ? os.dynoshell("island", "settingsPage", page) : os.dynoshell("island", "settings"),
        update: () => os.dynoshell("island", "settingsPage", "updates"),
        airdrop: paths => airdrop.send(paths),
        sound: name => sounds.play(name),
        forceQuit: () => questions.forceQuit(),
        logOut: () => questions.ask("log out"),
        dockHides: () => prefs.kept.dockHides = !prefs.kept.dockHides,
        lock: () => Quickshell.execDetached(["loginctl", "lock-session"]),
        controlCentre: () => os.island("control-centre"),
        notifications: () => os.island("notifications"),
        screenOff: () => dark.restart(),
        launch: id => catalogue.launch(id),
        recents: () => catalogue.recents.filter(id => catalogue.entryOf(id)).map(id => ({ label: catalogue.nameOf(id), run: () => catalogue.open(id) })),
        focus: address => wm.raise(address),
        hide: () => catalogue.hide(catalogue.active),
        hideOthers: () => { for (const id of catalogue.running) if (id !== catalogue.active) catalogue.hide(id) },
        showAll: () => { for (const a of wm.minimized) wm.tell("restore " + a) },
        quit: () => catalogue.quit(catalogue.active),
        emoji: () => os.island("input"),
        minimize: () => wm.tell("minimize active"),
        zoom: () => wm.zoom(wm.active),
        placeBack: () => wm.placeBack(wm.active),
        center: () => wm.dispatch("hl.dsp.window.center()"),
        place: (x, y, w, h) => wm.place(wm.active, x, y, w, h),
        fullScreen: () => wm.dispatch("hl.dsp.window.fullscreen({ mode = \"fullscreen\" })"),
        apps: () => horizon.toggle(),
        mission: () => overview.toggle("all"),
        expose: () => overview.toggle("app"),
        desktop: () => overview.toggle("desktop"),
        shortcuts: () => questions.shortcuts()
    })

    // A hand that is still moving would wake the screen again at once.
    Timer { id: dark; interval: 700; onTriggered: wm.dispatch("hl.dsp.dpms({ action = \"off\" })") }

    // From the shortcuts and gestures in /usr/share/dynos/hyprland.lua.
    Connections {
        target: wm
        function onSaid(what) { if (what === "option") os.options(); else if (what === "command") switcher.choose() }
        function onGesture(name, phase, amount) {
            if (phase !== "do") return overview.gesture(name, phase, amount)
            if (name === "nextWindow") return wm.raise(catalogue.nextWindow(amount))
            if (name === "tab") return switcher.step(amount)
            if (name === "mission") overview.toggle("all")
            else if (name === "app") overview.toggle("app")
            else if (name === "desktop") overview.toggle("desktop")
            else if (name.startsWith("place-")) { const [x, y, w, h] = name.slice(6).split(",").map(Number); wm.place(wm.active, x, y, w, h) }
            else if (os.act[name]) os.act[name]()
        }
    }
    function search(words) { horizon.toggle(); if (horizon.open && words) horizon.find(words) }
    function options() {                  // Option on its own: the menus, and away again
        handed.again()
        if (sheets.open) return sheets.close()
        if (served.open) return served.hide()
        served.show(Math.min(1, served.menus.length - 1))
    }
    IpcHandler {
        target: "desktop"
        function mission(what: string): void { overview.toggle(what || "all") }
        function horizon(find: string): void { os.search(find) }
        function apps(find: string): void { os.search(find) } // its name before
        function menu(which: int): void { served.show(which) }
        function systemMenu(): void { served.show(-1) }
        function about(): void { questions.about() }
        function shortcuts(): void { questions.shortcuts() }
        function ask(what: string): void { questions.ask(what) }
        function forceQuit(): void { questions.forceQuit() }
        function airdrop(paths: string): void { try { airdrop.send(JSON.parse(paths)) } catch (e) {} }
        function share(pipe: string, windows: string, screens: string): void { sharing.ask(pipe, windows, screens) }
        function tab(way: int): void { switcher.step(way) }
        function choose(): void { switcher.choose() }
        function downloads(): void { dock.toggleStack() }
        function dockMenu(id: string): void { if (sheets.open) return sheets.close(); const tile = dock.view.tileOf(id); if (tile) dock.menu(id, tile) }
        function sound(name: string): void { if (/^[a-z-]+$/.test(name)) sounds.play(name) }
        function state(): string { return JSON.stringify({ ground: { files: below.view.names, chosen: below.view.chosen, places: below.view.places, area: below.view.area, naming: below.view.naming }, stack: dock.stack.showing, badges: said.badges, windows: wm.windows.length, minimized: wm.minimized, active: catalogue.active, dock: catalogue.dock.map(d => d.id), dark: theme.dark, desktop: wm.desktop ? wm.desktop.id : 0, open: sheets.owner || served.owner, overview: overview.showing, menus: served.menus.map(m => m.title), items: (sheets.open ? sheets : served).items.map(i => i.label || "-").slice(0, 40) }) }
    }
}
