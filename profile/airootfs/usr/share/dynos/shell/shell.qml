//@ pragma UseQApplication
//@ pragma IconTheme Papirus
import QtQuick
import Quickshell
import Quickshell.Io
import "desktop"
import "look"
import "panels"
import "physics/Newton.js" as Newton

// The desktop of dynOS: menu bar, Dock, Mission Control, ⌘Tab and its questions. DynoShell runs beside it and brings the
// island, Spotlight, Control Centre, notifications, the wallpaper and the settings.
ShellRoot {
    id: os
    readonly property alias compositor: wm
    readonly property alias settings: prefs
    readonly property alias apps: catalogue
    readonly property alias menus: sheets
    readonly property alias appMenus: handed
    readonly property alias mission: overview
    readonly property alias look: theme
    readonly property alias plain: flat   // for what lies on a pane that has the glass already
    readonly property var screen: Quickshell.screens.find(s => wm.monitor && s.name === wm.monitor.name) || Quickshell.screens[0]
    property bool bright: false           // the wallpaper below the menu bar

    Compositor { id: wm }
    Settings { id: prefs }
    Apps { id: catalogue; compositor: wm; settings: prefs }
    AppMenus { id: handed; compositor: wm }
    Look { id: theme; dark: prefs.dark; accent: prefs.kept.accent; solid: prefs.kept.solid }
    Look { id: flat; dark: theme.dark; accent: theme.accent; solid: true }

    Menus { id: sheets; look: theme; screen: os.screen }
    Variants { id: bars; model: Quickshell.screens; Bar { required property var modelData; screen: modelData; desk: os } }
    Dock { id: dock; desk: os }
    Mission { id: overview; desk: os }
    Switcher { id: switcher; desk: os }
    Launcher { id: launcher; desk: os }
    Questions { id: questions; desk: os }

    // The compositor draws the glass and moves the windows: it gets the same look and the same physics.
    readonly property string worldly: JSON.stringify([theme.dark, theme.solid, prefs.kept.gravity, prefs.kept.friction, prefs.kept.amount, prefs.kept.minimizeEffect])
    onWorldlyChanged: inform()
    Component.onCompleted: inform()
    function inform() {
        const k = prefs.kept, shade = theme.dark ? "dark" : "light"
        Object.assign(Newton.world, { gravity: k.gravity, friction: k.friction, amount: k.amount })
        for (const what of ["gravity", "friction", "amount"]) wm.tell("physics " + what + " " + k[what])
        wm.tell("effect " + k.minimizeEffect + " 0")
        wm.tell("glass default " + shade + " 0.8 7")
        wm.tell("glass dynos-dock " + shade + " 0.85 1")
        wm.tell("glass dynos-switcher " + shade + " 0.8 4.5")
    }

    // The ink of the menu bar is chosen for what is below it.
    ColorQuantizer {
        source: prefs.wallpaper
        depth: 0
        rescaleSize: 64
        imageRect: Qt.rect(0, 0, 4096, 60)
        onColorsChanged: if (colors.length) os.bright = 0.2126 * colors[0].r + 0.7152 * colors[0].g + 0.0722 * colors[0].b > 0.6
    }

    function dynoshell(...words) { Quickshell.execDetached(["qs", "-c", "dynoshell", "ipc", "call", ...words]) }
    function island(what) { dynoshell("island", "toggle", what) }
    readonly property var act: ({
        press: shortcut => wm.press(shortcut),
        start: (...command) => Quickshell.execDetached(command),
        ask: what => questions.ask(what),
        about: () => questions.about(),
        aboutApp: id => { const e = catalogue.entryOf(id); os.dynoshell("island", "close"); Quickshell.execDetached(["notify-send", "-a", catalogue.nameOf(id), catalogue.nameOf(id), e && e.comment || ""]) },
        settings: () => os.dynoshell("island", "settings"),
        forceQuit: () => questions.forceQuit(),
        logOut: () => questions.ask("log out"),
        dockHides: () => prefs.kept.dockHides = !prefs.kept.dockHides,
        lock: () => Quickshell.execDetached(["loginctl", "lock-session"]),
        launch: id => catalogue.launch(id),
        recents: () => catalogue.recents.filter(id => catalogue.entryOf(id)).map(id => ({ label: catalogue.nameOf(id), run: () => catalogue.open(id) })),
        focus: address => wm.raise(address),
        hide: () => catalogue.hide(catalogue.active),
        hideOthers: () => { for (const id of catalogue.running) if (id !== catalogue.active) catalogue.hide(id) },
        showAll: () => { for (const a of wm.minimized) wm.tell("restore " + a) },
        quit: () => catalogue.quit(catalogue.active),
        emoji: () => os.island("input"),
        minimize: () => wm.tell("minimize active"),
        zoom: () => wm.place(wm.active, 0, 0, 1, 1),
        center: () => wm.dispatch("hl.dsp.window.center()"),
        place: (x, y, w, h) => wm.place(wm.active, x, y, w, h),
        fullScreen: () => wm.dispatch("hl.dsp.window.fullscreen({ mode = \"fullscreen\" })"),
        apps: () => launcher.toggle(),
        mission: () => overview.toggle("all"),
        expose: () => overview.toggle("app"),
        desktop: () => overview.toggle("desktop"),
        shortcuts: () => Quickshell.execDetached(["xdg-open", "/usr/share/doc/dynos/shortcuts.html"]),
        help: () => Quickshell.execDetached(["dynos-hub"])
    })

    // From the shortcuts and gestures in custom.lua.
    Connections {
        target: wm
        function onSaid(what) { if (what === "option") os.options() }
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
    function options() {                  // Option on its own: the menus, and away again
        if (sheets.open) return sheets.close()
        const bar = bars.instances.find(b => b.screen === os.screen) || bars.instances[0]
        bar.open(Math.min(2, bar.menus.length))
    }
    IpcHandler {
        target: "desktop"
        function mission(what: string): void { overview.toggle(what || "all") }
        function apps(find: string): void { launcher.toggle(); launcher.find(find) }
        function menu(which: int): void { bars.instances[0].open(which) }
        function about(): void { questions.about() }
        function ask(what: string): void { questions.ask(what) }
        function forceQuit(): void { questions.forceQuit() }
        function tab(way: int): void { switcher.step(way) }
        function choose(): void { switcher.choose() }
        function state(): string { return JSON.stringify({ windows: wm.windows.length, minimized: wm.minimized, active: catalogue.active, dock: catalogue.dock.map(d => d.id), dark: theme.dark, bright: os.bright, desktop: wm.desktop ? wm.desktop.id : 0, open: sheets.owner, menus: bars.instances[0].menus.map(m => m.title), items: sheets.items.map(i => i.label || "-").slice(0, 40) }) }
    }
}
