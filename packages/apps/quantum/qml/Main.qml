import QtQuick

// Quantum. The windows of one program share its settings, and tabs can move between them.
QtObject {
    id: app
    property Settings settings: Settings {}
    property list<TermWindow> windows
    property var closed: []               // tabs that were closed, to open them again: [{ tree, name, profile }]
    property Component maker: Component { TermWindow {} }

    // `state`: { tabs: [...], current }, as Room.describe() gives it; or nothing, for a window with one shell.
    function open(state, drop) {
        const w = maker.createObject(null, { app: app, drop: drop === true })
        windows.push(w)
        w.room.begin(state)
        w.show()
        return w
    }
    function forget(w) {
        windows = windows.filter(o => o !== w)
        if (windows.length) save()        // the last one stays written down, for the next time
    }
    function save() { later.restart() }
    property string saved: ""
    property Timer later: Timer {
        interval: 800
        onTriggered: {
            if (!app.windows.length) return
            const all = JSON.stringify(app.windows.filter(w => !w.drop).map(w => w.room.describe()))
            if (all === app.saved) return
            app.saved = all
            desk.remember("session", all)
            desk.keep(all)
        }
    }
    // After a restart a shell is back in its folder, and so is the way to a server. Any other command has done its work: it must
    // not begin again by itself.
    function harmless(state) {
        const tame = (t, own) => t.a ? { row: t.row, share: t.share, a: tame(t.a, own), b: tame(t.b, own) } : { folder: t.folder, command: t.command && (t.command[0] === "ssh" || String(t.command) === String(own)) ? t.command : [] }
        return { tabs: state.tabs.map(t => ({ tree: tame(t.tree, (settings.profiles[t.profile] || {}).command || []), name: t.name, profile: t.profile })), current: state.current }
    }

    property Connections ears: Connections {
        target: host
        function onCalled(what) { const w = app.windows.find(w => w.drop); if (what === "drop") w ? w.toggle() : app.open(null, true) }
        function onNoticed(id) { app.windows.forEach(w => w.room.show(id)) }
    }

    Component.onCompleted: {
        const asked = host.asked
        if (asked.drop) return void open(null, true)
        const special = asked.command.length || asked.folder || asked.title
        const last = desk.before.length ? desk.before.map(harmless) : settings.all.restore && !special ? JSON.parse(desk.remembered("session", "[]")) : []
        last.forEach(state => open(state))
        if (!last.length)
            open(special ? { tabs: [{ tree: { folder: asked.folder, command: asked.command }, name: asked.title }], current: 0 } : null)
    }
}
