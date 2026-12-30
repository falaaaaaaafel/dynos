pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Io

// The menus of the app in front, for the island: DynoShell shows them in its pill bar (packages/dynoshell/app-menus.patch).
// The two talk over a socket, one JSON object a line. The island says { open: which }, { into: item }, { back }, { choose:
// item }, { closed }; this says { titles }, { which, inside, items }, { show: which } and { hide }.
Item {
    id: server
    required property var menus           // [{ title, items } or { title, entry }], the app's own first
    required property var system          // () => what the menu of the system holds
    required property var load            // (menu, done): asks the app what is in its menu
    readonly property int none: -2
    property int which: none              // the open one; -1 is the system's
    property var held: []                 // the menus as they were when it opened: an app may change its own meanwhile
    property var levels: []               // [{ name, items }], the submenu that is seen comes last
    readonly property bool open: which !== none
    readonly property string owner: which === -1 ? "bar system" : open ? "bar " + held[which].title : ""
    readonly property var items: levels.length ? levels[levels.length - 1].items : []

    readonly property string titles: JSON.stringify({ titles: menus.map(m => m.title) })
    onTitlesChanged: if (!open) tell(titles)

    function show(which) { tell(JSON.stringify({ show: which })) }
    function hide() { tell('{"hide":true}') }

    property var linked: []
    function tell(line) { for (const socket of linked) { socket.write(line + "\n"); socket.flush() } }
    function send() {
        tell(JSON.stringify({ which: which, inside: levels.length > 1 ? levels[levels.length - 1].name : "", items: items.map(i => i.line ? { line: true } :
            { label: i.label || "", key: i.key || undefined, off: i.off || i.heading || undefined, checked: i.checked, more: i.items || i.load ? true : undefined }) }))
    }

    property int turn: 0                  // an answer that comes after the next question is dropped
    function enter(name, ask) {
        const mine = ++turn
        ask(items => { if (mine !== turn || !open) return; levels = levels.concat([{ name: name, items: items }]); send() })
    }
    function hear(line) {
        let what
        try { what = JSON.parse(line) } catch (e) { return console.warn("not JSON: " + line.slice(0, 80)) }
        if (what.open !== undefined) {
            const all = open ? held : menus, at = what.open
            if (at !== -1 && !all[at]) return
            held = all
            levels = []
            which = at
            enter("", at === -1 ? done => done(system()) : all[at].entry ? done => load(all[at], done) : done => done(all[at].items))
        } else if (what.into !== undefined) {
            const item = items[what.into]
            if (item && (item.load || item.items)) enter(item.label, item.load || (done => done(item.items)))
        } else if (what.back && levels.length > 1) {
            ++turn
            levels = levels.slice(0, -1)
            send()
        } else if (what.choose !== undefined) {
            const item = items[what.choose]
            if (item && item.run && !item.off) { wait.run = item.run; wait.restart() }
        } else if (what.closed) end()
    }
    function end() {
        if (!open) return
        ++turn
        which = none
        levels = []
        held = []
        tell(titles)
    }
    Timer { id: wait; property var run; interval: 120; onTriggered: run() }   // until the app has the keyboard again

    SocketServer {
        active: true
        path: Quickshell.env("XDG_RUNTIME_DIR") + "/dynos-menus.sock"
        handler: Component {
            Socket {
                id: socket
                parser: SplitParser { onRead: line => server.hear(line) }
                onConnectedChanged: {
                    server.linked = server.linked.filter(s => s !== socket)
                    if (!connected) return server.end()
                    server.linked = server.linked.concat([socket])
                    write(server.titles + "\n")
                    flush()
                }
            }
        }
    }
}
