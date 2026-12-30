pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Io

// The menus of the app in front, for the island: DynoShell shows them in its pill bar (packages/dynoshell/island.patch).
// The two talk over a socket, one JSON object a line. The island says { open: which }, { into: item, at: level }, { back: how
// many levels stay }, { choose: item, at: level }, { closed }; this says { titles }, { which, levels: [{ name, open, items }] },
// { show: which } and { hide }. Level 0 is the menu itself, `open` the item of it that the next level belongs to.
Item {
    id: server
    required property var menus           // [{ title, items } or { title, entry }], the app's own first
    required property var system          // () => what the menu of the system holds
    required property var load            // (menu, done): asks the app what is in its menu
    readonly property int none: -2
    property int which: none              // the open one; -1 is the system's
    property var held: []                 // the menus as they were when it opened: an app may change its own meanwhile
    property var levels: []               // [{ name, items, open }], the submenu that was opened last comes last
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
        tell(JSON.stringify({ which: which, levels: levels.map(level => ({ name: level.name, open: level.open, items: level.items.map(i => i.line ? { line: true } :
            { label: i.label || "", key: i.key || undefined, off: i.off || i.heading || undefined, checked: i.checked, more: i.items || i.load ? true : undefined }) })) }))
    }

    property int turn: 0                  // an answer that comes after the next question is dropped
    function enter(name, ask, at, index) {   // below level `at`, for its item `index`
        const mine = ++turn, above = at === undefined ? [] : levels.slice(0, at).concat([Object.assign({}, levels[at], { open: index })])
        ask(items => { if (mine !== turn || !open) return; levels = above.concat([{ name: name, items: items }]); send() })
    }
    function levelOf(what) { return what.at === undefined ? levels.length - 1 : what.at }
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
            const at = levelOf(what), item = levels[at] && levels[at].items[what.into]
            if (item && !item.off && (item.load || item.items)) enter(item.label, item.load || (done => done(item.items)), at, what.into)
        } else if (what.back !== undefined) {
            const stay = Math.max(1, what.back === true ? levels.length - 1 : what.back)
            if (stay >= levels.length) return
            ++turn
            levels = levels.slice(0, stay).map((level, at) => at === stay - 1 ? { name: level.name, items: level.items } : level)
            send()
        } else if (what.choose !== undefined) {
            const at = levelOf(what), item = levels[at] && levels[at].items[what.choose]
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
