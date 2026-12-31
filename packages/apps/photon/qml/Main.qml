import QtQuick
import Dynos.Photon 1.0

// The windows of Photon. The program stays as long as one of them is open, something is recorded or on its way out.
QtObject {
    id: app
    property var windows: []              // those that play
    property var taker: null              // the one that records
    property Component film: Component {
        FilmWindow {
            id: one
            onNewWindow: paths => app.show(paths)
            onRecord: kind => app.record(kind)
            onPreferred: prefs => { for (const other of app.windows) if (other !== one) other.theatre.prefs = prefs }
            onActiveChanged: if (active) photon.used(one.player)
            onClosing: close => { if (close.accepted) app.leave(one) }
        }
    }
    property Component records: Component {
        RecordWindow {
            id: tape
            onClosing: close => { if (close.accepted) { app.taker = null; tape.destroy(); app.finish() } }
        }
    }
    property Component dialogs: Component { Choose { onGiven: uris => photon.chooser.answer(uris) } }
    property var dialog: null

    function show(paths) {
        const w = film.createObject(null, { player: photon.make() })
        windows = windows.concat([w])
        photon.used(w.player)
        if (paths.length) w.theatre.openHere(paths)
        return w
    }
    readonly property string held: JSON.stringify(windows.map(w => w.theatre.held))
    onHeldChanged: desk.keep(held)
    // Into a window that has nothing yet, or into a new one.
    function open(paths) {
        const free = windows.find(w => w.theatre.empty)
        if (free) { free.theatre.openHere(paths); free.requestActivate() } else show(paths)
    }
    function record(kind) {
        if (!taker) taker = records.createObject(null)
        else if (taker.runs) { taker.requestActivate(); return }
        taker.start(kind)
        taker.requestActivate()
    }
    function leave(w) {
        windows = windows.filter(other => other !== w)
        const p = w.player
        w.destroy()                       // first the window, then what it shows
        photon.done(p)
        finish()
    }
    function finish() { if (!windows.length && !taker && !photon.queue.busy && (photon.recorder.state === "" || photon.recorder.state === "ready")) { photon.keep(); Qt.quit() } }
    property var hears: Connections {
        target: photon
        function onWanted(what) { if (what.length) app.open(what); else if (app.windows.length) app.windows[app.windows.length - 1].requestActivate(); else app.show([]) }
        function onRecordWanted(kind) { app.record(kind) }
        function onRaiseWanted() { const w = app.taker && app.taker.runs ? app.taker : app.windows[app.windows.length - 1]; if (w) { w.raise(); w.requestActivate() } }
        function onQuitWanted() { for (const w of app.windows.slice()) w.close(); if (app.taker) app.taker.close() }
    }
    // A recording is there: it is opened. One that was cut short and has been put together comes the same way.
    property var tapes: Connections {
        target: photon.recorder
        function onSaved(path, trouble) {
            if (trouble) { if (app.taker) app.taker.failed(trouble); else if (app.windows.length) app.windows[0].theatre.say(trouble); return }
            app.open([path])
            if (app.taker) app.taker.close()
        }
    }
    property var works: Connections { target: photon.queue; function onChanged() { Qt.callLater(app.finish) } }
    property var asks: Connections {
        target: photon.chooser
        function onWanted(what) { if (!app.dialog) app.dialog = app.dialogs.createObject(app.windows.length ? app.windows[0].contentItem : app.taker.contentItem); app.dialog.put(what) }
    }
    Component.onCompleted: {
        if (photon.leaves) return
        photon.recorder.findLeftovers()
        for (const state of desk.before) show([]).theatre.resume(state)
        if (orders.record) record(orders.record); else if (orders.open.length || !windows.length) show(orders.open)
    }
}
