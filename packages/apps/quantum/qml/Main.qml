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
    property Timer later: Timer {
        interval: 800
        onTriggered: desk.remember("session", JSON.stringify(app.windows.filter(w => !w.drop).map(w => w.room.describe())))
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
        const last = settings.all.restore && !special ? JSON.parse(desk.remembered("session", "[]")) : []
        last.forEach(state => open(state))
        if (!last.length)
            open(special ? { tabs: [{ tree: { folder: asked.folder, command: asked.command }, name: asked.title }], current: 0 } : null)
    }
}
