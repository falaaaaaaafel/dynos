pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Io
import "Reopen.js" as Reopen

// After a restart, a crash or an empty battery the same windows are back where they were. What is open is written down a moment
// after it changes, in ~/.local/state/dynos/reopen/windows.json. At the next login the app that was in front starts first and
// the others behind it, one after the other; reopen.lua has a place ready for each window before it is there.
Item {
    id: reopen
    required property var desk
    readonly property var compositor: desk.compositor
    readonly property var catalogue: desk.apps
    readonly property string session: (Quickshell.env("HYPRLAND_INSTANCE_SIGNATURE") || "").split("_").slice(1).join("_")
    readonly property string folder: desk.settings.state + "/reopen"
    readonly property int stays: 10000    // ms: an app that is there for so long did not crash while it was reopened

    property var open: []                 // apps, as they were found last
    property var waiting: []              // those that were open and have yet to come, or did not
    property var tries: ({})              // id: how often it was started here and did not stay
    property var tried: ({})              // the same, before this session
    property var queue: []                // of `waiting`: not started yet
    property var started: []              // [{ app, before: [address], at: when, came, unit }], until all is over
    property var was: ({})                // address: the box of a window before it filled the screen
    property var opened: ({})             // process: the files it was started with
    property bool begun: false
    property bool leaving: false

    // ---- what was open -----------------------------------------------------------------------------------------------------
    property var kept: null
    FileView {
        id: own
        path: reopen.folder + "/windows.json"
        printErrors: false
        atomicWrites: true
        onLoaded: if (!reopen.kept) { try { reopen.kept = JSON.parse(text()) || {} } catch (e) { reopen.kept = {} } }
        onLoadFailed: if (!reopen.kept) reopen.kept = {}
    }
    readonly property bool able: kept !== null && session !== "" && desk.settings.ready && catalogue.all.length > 0 && Quickshell.screens.length > 0
    onAbleChanged: if (able && !begun) Qt.callLater(begin)

    Component.onCompleted: catalogue.comes = sooner
    function begin() {
        if (begun) return
        begun = true
        if (kept.session === session) {   // only the desktop started again
            tries = kept.tries || {}
            waiting = (kept.apps || []).filter(app => app.waits)
            return look()
        }
        const all = desk.settings.kept.reopenWindows ? Reopen.plan(kept) : { apps: [], tries: {}, skipped: [], desktop: 1 }
        tries = tried = all.tries
        waiting = all.apps.filter(app => catalogue.entryOf(app.id) && !catalogue.windowsOf(app.id).length) // or somebody was quicker
        queue = waiting
        for (const id of all.skipped) Quickshell.execDetached(["notify-send", "-a", catalogue.nameOf(id), catalogue.nameOf(id) + " was not reopened", "It quit unexpectedly the last two times."])
        if (!queue.length) { sweep(); return look() }
        if (!compositor.desktop || compositor.desktop.id !== all.desktop) compositor.show(all.desktop)
        prepare()
        next()
    }

    // ---- one after the other -------------------------------------------------------------------------------------------------
    function prepare() { compositor.lua("dofile(" + compositor.text(Quickshell.shellDir + "/../reopen.lua") + ")") }
    // Every place that a window of this app has yet to take.
    function expect(id) {
        const rows = {}, screens = [...Quickshell.screens].map(s => ({ name: s.name, width: s.width, height: s.height }))
        for (const place of places(id)) rows[place.class] = []
        for (const place of places(id).slice(fresh(id).length)) rows[place.class].push(Reopen.placed(place, screens))
        for (const name in rows) compositor.lua("DYNOS_REOPEN.expect(" + Reopen.lua(name) + ", " + Reopen.lua(rows[name]) + ")")
    }
    function next() {
        turn.stop()
        if (!queue.length) return
        // Two programs of one app, as two Quantums: which window belongs to which is only known one at a time.
        const at = queue.findIndex(app => !started.some(one => !one.came && one.app.id === app.id && Date.now() - one.at < stays)), first = !started.length
        if (at < 0) return turn.restart()
        const app = queue[at]
        queue = queue.filter((_, i) => i !== at)
        if (catalogue.windowsOf(app.id).length > (programs(app.id).length ? fresh(app.id).length : 0)) {
            waiting = waiting.filter(other => other.id !== app.id) // somebody opened it another way
            return next()
        }
        tries = Object.assign({}, tries, { [app.id]: (tried[app.id] || 0) + 1 })
        write()                           // before it starts: it might take everything with it
        const unit = first ? "" : "dynos-reopen-" + session + "-" + started.length + ".scope"
        started = started.concat([{ app: app, before: catalogue.windowsOf(app.id).map(w => w.address), at: Date.now(), came: false, unit: unit }])
        expect(app.id)
        start(app, unit)
        turn.interval = first ? 4000 : 2000
        turn.restart()
        patience = 4
        over.restart()
    }
    // A click in the Dock on one that has yet to come: it comes at once, with its windows, and in front.
    function sooner(id) {
        const app = queue.find(app => app.id === id)
        if (!app) return false
        queue = [Reopen.ahead(app)].concat(queue.filter(other => other !== app))
        Qt.callLater(next)
        return true
    }
    Timer { id: turn; onTriggered: reopen.next() }

    // The ones behind get a fifth of the processor while the first one still loads, and the rest is over soon.
    function start(app, unit) {
        const entry = catalogue.entryOf(app.id), web = /^(firefox|org\.mozilla\.firefox)/i.test(app.id), chrome = /^(chromium|google-chrome|brave-browser|microsoft-edge|vivaldi)/i.test(app.id)
        const plain = entry.runInTerminal ? ["dynos-quantum", "-e", ...entry.command] : [...entry.command]
        // Files that are gone meanwhile are left out.
        const files = ["sh", "-c", 'for f do shift; [ -e "$f" ] && set -- "$@" "$f"; done; exec gtk-launch "$0" "$@"', entry.id, ...app.files]
        const command = app.files.length ? files : chrome ? plain.concat(["--restore-last-session"]) : plain
        const what = app.state || (web ? session : "")
        Quickshell.execDetached({
            command: ["systemd-run", "--user", "--scope", "--quiet", "--collect", "--slice=app.slice", ...(unit ? ["--unit=" + unit, "--property=CPUWeight=20"] : []), "--", ...(what ? ["env", "DYNOS_REOPEN=" + what] : []), ...command],
            workingDirectory: entry.workingDirectory || ""
        })
    }
    function programs(id) { return started.filter(one => one.app.id === id) }
    function places(id) { return [].concat(...programs(id).map(one => one.app.windows)) }
    // Its windows that came since, in the order of their places.
    function fresh(id) {
        const before = programs(id)[0].before
        return catalogue.windowsOf(id).filter(w => !before.includes(w.address)).sort((a, b) => parseInt(a.stableId, 16) - parseInt(b.stableId, 16))
    }
    function hear() {
        for (const one of started) {
            const id = one.app.id, mine = fresh(id), all = places(id)
            mine.forEach((w, i) => { const place = all[i]; if (place && place.full && !was[w.address]) was[w.address] = [place.x, place.y, place.w, place.h] })
            if (one.came || mine.length <= programs(id).indexOf(one)) continue
            one.came = true
            over.restart()
            if (one === started[started.length - 1]) { turn.interval = started.length === 1 ? 300 : 60; turn.restart() }
        }
        look()
    }
    Connections { target: reopen.compositor; enabled: reopen.begun; function onWindowsChanged() { reopen.hear() } }
    Connections {                         // the settings were read again: the compositor has forgotten the places
        target: Hyprland
        enabled: reopen.started.length > 0
        function onRawEvent(event) { if (event.name === "configreloaded") { reopen.prepare(); for (const id of new Set(reopen.started.map(one => one.app.id))) reopen.expect(id) } }
    }

    property int patience: 0
    Timer { id: over; interval: reopen.stays; onTriggered: if (reopen.queue.length || reopen.started.some(one => !one.came) && --reopen.patience > 0) restart(); else reopen.settle() }
    function settle() {                   // who is here has come back; who is not is tried once more next time
        const units = started.map(one => one.unit).filter(unit => unit)
        arrived()
        started = []
        compositor.lua("if DYNOS_REOPEN then DYNOS_REOPEN.finish() end")
        if (units.length) Quickshell.execDetached(["sh", "-c", 'for unit do systemctl --user --quiet set-property --runtime "$unit" CPUWeight= 2>/dev/null; done', "sh", ...units])
        sweep()
        save()
    }
    function arrived() {
        const here = started.filter(one => fresh(one.app.id).length).map(one => one.app.id), left = Object.assign({}, tries)
        for (const id of here) delete left[id]
        tries = left
        waiting = waiting.filter(app => !here.includes(app.id))
    }
    // What the windows of earlier sessions held, but for apps that may still come.
    function sweep() {
        const stay = [session].concat(waiting.map(app => app.state.split("/").slice(-2)[0]).filter(name => name))
        Quickshell.execDetached(["find", folder, "-mindepth", "1", "-maxdepth", "1", "-type", "d", ...[].concat(...stay.map(name => ["!", "-name", name])), "-exec", "rm", "-rf", "{}", "+"])
    }

    // ---- what is open ----------------------------------------------------------------------------------------------------------
    property string shape: ""
    property string order: ""
    function look() {
        if (!begun || leaving) return
        was = boxes(compositor.windows)   // at once: who fills the screen right after it was moved goes back there
        const shape = Reopen.shape(compositor.windows, compositor.desktop ? compositor.desktop.id : 1), order = Reopen.order(compositor.windows)
        // When the computer shuts down, the windows go one by one: that must not be written down, and in two seconds we are gone too.
        if (shape !== reopen.shape) { soon.interval = 2500; soon.restart() } else if (order !== reopen.order && !soon.running) { soon.interval = 10000; soon.restart() }
        reopen.shape = shape
        reopen.order = order
    }
    Timer { id: soon; onTriggered: reopen.save() }

    function save(then) {
        compositor.ask("j/clients", answer => {
            try { find(JSON.parse(answer)); write() } catch (e) { console.warn("the windows could not be written down") }
            if (then) then()
        })
    }
    readonly property var screens: [...Hyprland.monitors.values].map(m => ({ id: m.id, name: m.name, x: m.x, y: m.y }))
    function boxes(windows) {
        const all = {}
        for (const w of windows) {
            const at = screens.find(s => s.id === w.monitor) || { x: 0, y: 0 }
            if (!(w.fullscreen > 0)) all[w.address] = [w.at[0] - at.x, w.at[1] - at.y, w.size[0], w.size[1]]
            else if (was[w.address]) all[w.address] = was[w.address]
        }
        return all
    }
    function find(clients) {
        const files = {}
        for (const w of clients) if (opened[w.pid]) files[w.pid] = opened[w.pid]
        was = boxes(clients)
        opened = files
        open = Reopen.apps(clients, { screens: screens, was: was, filesOf: filesOf, stateOf: stateOf, idOf: w => { const entry = catalogue.entryOf(w.class); return entry && !entry.noDisplay ? entry.id : "" } })
        const here = open.map(app => app.id)
        if (!started.length) {            // one that did not come was started by hand
            waiting = waiting.filter(app => !here.includes(app.id))
            for (const id of here) if (tries[id]) { const left = Object.assign({}, tries); delete left[id]; tries = left }
        }
    }
    function stateOf(id, process) { return /^org\.dynos\.(Vault|Quantum|Prism|Photon)$/.test(id) ? folder + "/" + session + "/" + id.slice(10).toLowerCase() + "-" + process + ".json" : "" }
    function filesOf(id, process) {
        if (catalogue.ours(id) || /firefox|thunderbird/i.test(id)) return []
        if (!opened[process]) {
            const view = words.createObject(reopen, { path: "/proc/" + process + "/cmdline" })
            opened[process] = Reopen.filesOf(view.text().split("\0"), [...catalogue.entryOf(id).command])
            view.destroy()
        }
        return opened[process]
    }
    Component { id: words; FileView { blockLoading: true; printErrors: false } }

    property string written: ""
    function write() {
        const text = JSON.stringify({ session: session, desktop: compositor.desktop && compositor.desktop.id > 0 ? compositor.desktop.id : 1, tries: tries, apps: Reopen.whole(open, waiting) })
        if (text !== written) own.setText(text)
        written = text
    }

    // ---- the end ---------------------------------------------------------------------------------------------------------------
    // `again`: what is open now comes back. `done` is called when that is written down; from then on windows may close.
    function leave(again, done) {
        leaving = true
        for (const timer of [soon, turn, over]) timer.stop()
        queue = []
        arrived()
        last.done = done
        last.restart()
        if (again) return save(() => last.go())
        open = []
        waiting = []
        tries = {}
        write()
        last.go()
    }
    Timer {
        id: last                          // no answer from the compositor is no reason to stay
        property var done: null
        interval: 1000
        onTriggered: go()
        function go() {
            stop()
            const then = done
            done = null
            if (!then) return
            own.waitForJob()
            mark.setText(reopen.session)
            mark.waitForJob()
            then()
        }
    }
    function stay() {                     // an app did not want to close: nothing happened
        leaving = false
        mark.setText("")
        if (started.length) over.restart()
        shape = ""
        look()
    }
    // Tells our apps and Firefox that their windows close because the session ends (Desk.cpp, dynos.cfg).
    FileView { id: mark; path: Quickshell.env("XDG_RUNTIME_DIR") + "/dynos-leaving"; preload: false; printErrors: false; atomicWrites: true }
}
