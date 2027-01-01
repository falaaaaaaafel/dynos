import QtQuick
import Quickshell
import Quickshell.Io

// The desktop's own settings, in ~/.config/dynos/desktop.json. Light or dark comes from DynoShell, so there is one switch
// for it. look.json tells our apps (packages/apps/common/Desk.cpp).
Item {
    id: settings
    readonly property string home: Quickshell.env("HOME")
    readonly property string config: (Quickshell.env("XDG_CONFIG_HOME") || home + "/.config")
    readonly property string state: (Quickshell.env("XDG_STATE_HOME") || home + "/.local/state") + "/dynos"
    readonly property alias kept: kept
    property bool ready: false
    property bool dark: true
    property string wallpaper: ""

    FileView {
        id: own
        path: settings.config + "/dynos/desktop.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        onAdapterUpdated: if (settings.ready) writeAdapter()
        onLoaded: settings.ready = true
        onLoadFailed: settings.ready = true // the first start: nobody has changed anything yet
        JsonAdapter {
            id: kept
            property string accent: "#0a84ff"
            property bool solid: false
            property real clearness: 0.8           // of the glass, 0 to 1: of every window and panel, and of the island
            property real bend: 0.6                // how much the edge of the glass bends what is behind it, 0 to 1
            property real blur: 0.25               // how soft the glass makes it, 0 (not at all) to 1
            property real gravity: 9.80665
            property real friction: 0.35
            property real amount: 1
            property real tempo: 1.6
            property list<string> pinned: ["org.dynos.Vault", "firefox", "org.mozilla.Thunderbird", "org.dynos.Quantum", "org.gnome.TextEditor", "org.dynos-crafts.Theorem", "org.dynos.Sigma", "dynos-settings"]
            property real dockSize: 52
            property real dockMagnified: 1.55
            property string dockEdge: "bottom"
            property bool dockHides: false
            property bool dockRecents: true
            property string minimizeEffect: "genie"
            property bool minimizeIntoApp: true    // into the icon of the app; off: each window gets a place of its own beside the Trash
            property bool sounds: true
            property real soundLevel: 0.6
            property string downloadsView: "auto"  // or fan, grid, list
            property string downloadsSort: "added" // or name, kind
            property bool edgeTiling: true         // a window that is carried to an edge of the screen fills that part of it
            property bool reopenWindows: true      // after a restart the windows are back (desktop/Reopen.qml)
            property bool desktopFiles: true       // what is in the folder Desktop lies on the screen
            property bool desktopDisks: false      // the disks inside this Mac lie there too; what is plugged in always does
            property string desktopSort: ""        // by hand, or name, kind, added
            property bool desktopStacks: false     // they lie in piles
            property string desktopStacksBy: "kind" // or added, modified, size, tag (ground/Piles.js)
            // What a corner of the screen does when the pointer is pushed into it (panels/Corners.qml); "": nothing.
            property string cornerTopLeft: ""
            property string cornerTopRight: ""
            property string cornerBottomLeft: ""
            property string cornerBottomRight: ""
        }
    }

    FileView {
        id: dynoshell
        path: settings.config + "/dynoshell/settings.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        onLoaded: {
            let all
            try { all = JSON.parse(text()) } catch (e) { return } // it is being written
            settings.dark = all.appearanceMode !== "light"
            settings.known = true
            settings.wallpaper = all.wallpaperEnabled && all.wallpaperPath ? "file://" + all.wallpaperPath : ""
        }
    }

    // Other apps hear of it through GNOME's settings: GTK reads them itself, the rest asks the desktop portal.
    readonly property string named: {
        const c = Qt.color(String(kept.accent)), hue = c.hslHue * 360, far = h => Math.min(Math.abs(h - hue), 360 - Math.abs(h - hue))
        if (c.hslSaturation < 0.2) return "slate"
        return [["blue", 210], ["teal", 188], ["green", 135], ["yellow", 48], ["orange", 35], ["red", 3], ["pink", 349], ["purple", 280]].reduce((a, b) => far(b[1]) < far(a[1]) ? b : a)[0]
    }
    readonly property var told: [["color-scheme", dark ? "prefer-dark" : "default"], ["gtk-theme", dark ? "dynOS-dark" : "dynOS"], ["accent-color", named]]
    onToldChanged: if (known) tell.restart()
    property bool known: false            // DynoShell's file has been read
    onKnownChanged: tell.restart()
    Timer { id: tell; interval: 200; onTriggered: { for (const [key, value] of settings.told) Quickshell.execDetached(["gsettings", "set", "org.gnome.desktop.interface", key, value]) } }

    readonly property string look: JSON.stringify({ dark: dark, accent: String(kept.accent), solid: kept.solid, bend: kept.bend, blur: kept.blur, physics: { gravity: kept.gravity, friction: kept.friction, amount: kept.amount, tempo: kept.tempo } })
    onLookChanged: if (ready) out.setText(look)
    onReadyChanged: out.setText(look)
    FileView { id: out; path: settings.state + "/look.json"; preload: false; printErrors: false; atomicWrites: true }
}
