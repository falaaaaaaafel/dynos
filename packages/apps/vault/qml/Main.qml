import QtQuick

// The windows of Vault. The program stays as long as one of them is open or something is still being done.
QtObject {
    id: app
    property var windows: []
    property Component window: Component {
        VaultWindow {
            vault: app.files
            onNewWindow: location => app.show(location, [])
            onPreferred: prefs => { for (const other of app.windows) other.space.prefs = prefs }
            onActiveChanged: if (active) app.bring(this)
            onClosing: app.leave(this)
        }
    }
    readonly property var files: vault
    function show(location, picks, more) {
        const w = window.createObject(null, { "space.start": location, "space.picks": picks, "space.wantsInfo": more === "info", "space.wantsLook": more === "look" })
        windows = windows.concat([w])
        bring(w)
        return w
    }
    readonly property string held: JSON.stringify(windows.map(w => w.space.held))
    onHeldChanged: desk.keep(held)
    function folderOf(path) { return path.slice(0, path.lastIndexOf("/")) || "/" }
    function bring(w) { for (const other of windows) other.space.front = other === w }
    function leave(w) {
        windows = windows.filter(other => other !== w)
        w.destroy()
        if (windows.length) bring(windows[windows.length - 1]); else finish()
    }
    function finish() { if (!windows.length && !vault.jobs.busy) Qt.quit() }
    // How far it is, on the icon in the Dock. What is over in a moment is not worth a word.
    property bool told: false
    property real since: 0
    function tell() {
        const long_ = vault.jobs.jobs.some(j => !j.quick && !j.over)
        if (long_ || told) desk.tell(long_ ? vault.jobs.fraction : -1)
        if (long_ && !told) since = Date.now()
        told = long_
    }
    property var hears: Connections {
        target: vault
        function onWanted(location, picks) { app.show(location, picks) }
        function onInfoWanted(paths) { app.show(app.folderOf(paths[0]), [paths[0]], "info") }
        function onLookWanted(path) { app.show(app.folderOf(path), [path], "look") }
    }
    property var works: Connections {
        target: vault.jobs
        function onChanged() { Qt.callLater(app.finish); app.tell() }
        function onProgress() { app.tell() }
        // Who waited longer than ten seconds has looked away.
        function onFinished(made, into, verb) { if (verb === "empty") desk.sound("trash-empty"); else if (app.since && Date.now() - app.since > 10000) desk.sound("complete"); app.since = 0 }
        function onTroubled() { desk.sound("dialog-error") }
        function onAsking() { if (!app.windows.length) app.show(vault.home, []).space.settle(vault.jobs.jobs.find(j => j.question.name)) }
    }
    // Started because somebody wants something: if nobody says what, there is no reason to stay.
    property var waits: Timer { interval: 20000; running: vault.quiet; onTriggered: app.finish() }
    Component.onCompleted: {
        if (vault.quiet) return
        for (const state of desk.before) show(state.tabs.length ? state.tabs[0][0] : "", []).space.resume(state)
        if (!given.length && !windows.length) show("", [])
        for (const location of given) { const e = vault.entry(location); if (location.startsWith("/") && e.path && !e.folder) show(location.slice(0, location.lastIndexOf("/")) || "/", [location]); else show(location, []) }
    }
}
