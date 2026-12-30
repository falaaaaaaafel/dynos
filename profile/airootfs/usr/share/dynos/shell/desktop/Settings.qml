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
            property real gravity: 9.80665
            property real friction: 0.35
            property real amount: 1
            property list<string> pinned: ["org.dynos.Vault", "firefox", "org.mozilla.Thunderbird", "org.dynos.Quantum", "org.gnome.TextEditor", "libreoffice-writer", "org.dynos.Sigma", "dynos-hub", "dynos-settings"]
            property real dockSize: 52
            property real dockMagnified: 1.55
            property string dockEdge: "bottom"
            property bool dockHides: false
            property bool dockRecents: true
            property string minimizeEffect: "genie"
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
            settings.wallpaper = all.wallpaperEnabled && all.wallpaperPath ? "file://" + all.wallpaperPath : ""
        }
    }

    readonly property string look: JSON.stringify({ dark: dark, accent: String(kept.accent), solid: kept.solid, physics: { gravity: kept.gravity, friction: kept.friction, amount: kept.amount } })
    onLookChanged: if (ready) out.setText(look)
    onReadyChanged: out.setText(look)
    FileView { id: out; path: settings.state + "/look.json"; preload: false; printErrors: false; atomicWrites: true }
}
