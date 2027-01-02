import QtQuick

// The windows of Prism. The program stays as long as one of them is open.
QtObject {
    id: app
    property var windows: []
    property Component window: Component {
        PrismWindow {
            prism: app.files
            onNewWindow: urls => app.show(urls)
            onPreferred: prefs => { for (const other of app.windows) other.space.prefs = prefs }
            onActiveChanged: if (active) app.bring(this)
            onClosing: e => { if (space.ready) app.leave(this); else { e.accepted = false; Qt.callLater(space.leave) } }
        }
    }
    readonly property var files: prism
    function show(urls, marking) {
        const w = window.createObject(null, {})
        w.space.marking = marking === true
        windows = windows.concat([w])
        bring(w)
        if (urls.length) w.space.open(urls)
        return w
    }
    readonly property string held: JSON.stringify(windows.map(w => w.space.held))
    onHeldChanged: desk.keep(held)
    function bring(w) { for (const other of windows) other.space.front = other === w }
    function leave(w) {
        windows = windows.filter(other => other !== w)
        const files = w.space.all()
        w.space.sleep()
        w.destroy()
        Qt.callLater(() => files.forEach(f => prism.close(f)))
        if (windows.length) bring(windows[windows.length - 1]); else Qt.quit()
    }
    property var hears: Connections {
        target: prism
        function onWanted(urls, marking) {         // another start of Prism: a window that has nothing takes it, or a new one
            const free = app.windows.find(w => !w.space.folio)
            if (!urls.length) return app.show([])
            if (free) { free.space.marking = free.space.marking || marking; free.space.open(urls); free.requestActivate() } else app.show(urls, marking)
        }
    }
    Component.onCompleted: { for (const all of desk.before) show([]).space.resume(all); if (given.length || !windows.length) show(given, marks) }
}
