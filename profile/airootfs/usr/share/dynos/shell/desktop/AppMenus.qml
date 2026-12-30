pragma ComponentBehavior: Bound
import QtQuick
import Quickshell.Io
import "../menus/AppMenus.js" as Read

// The menus that apps hand over. The compositor knows where those of a Wayland window are, menu-registrar those of an X11
// one, an app of GTK has them below its own name, and our own apps answer for themselves (packages/apps/common/Menus.hpp). Everything goes through busctl, which every system has.
Item {
    id: menus
    required property var compositor
    property var found: ({})              // address: { service, path, gtk: path of the actions, own: ours, titles: [{ title, … }] }

    Component {
        id: once
        Process {
            id: process
            required property var done
            stdout: StdioCollector { id: said }
            running: true
            onExited: code => { process.done(code === 0 ? said.text : ""); process.destroy() }
        }
    }
    function run(words, done) { once.createObject(menus, { command: words, done: done }) }
    function call(words, done) { run(["busctl", "--user", "--json=short", "--timeout=2", "--auto-start=no", "--", "call", ...words.map(String)], text => done(Read.answer(text))) }

    function put(address, entry) { found = Object.assign({}, found, { [address]: entry }) }
    function titlesOf(address) { const e = found[address]; return e && e.titles.length ? e.titles : null }

    Connections {
        target: menus.compositor
        function onSaid(what, about) { if (what === "menus") { menus.forget(about); menus.look() } }
        function onActiveChanged() { menus.look() }
        function onWindowsChanged() { if (menus.unlisted) menus.look() }
    }
    function forget(address) { const rest = Object.assign({}, found); delete rest[address]; found = rest }

    property bool unlisted: false         // the window in front is not in the list yet: the compositor names it first, and lists it a moment later
    property var asked: ({})              // how often a window of GTK was asked in vain: LibreOffice has its menus some seconds after its window
    Timer { id: later; interval: 1000; onTriggered: menus.look() }
    function look() {
        const address = compositor.active
        if (!address) return
        const window = compositor.windows.find(w => w.address === address)
        unlisted = !window
        if (!window) return
        if (found[address]) return titles(address)
        if (window.class.startsWith("org.dynos.")) return take(address, { service: "org.dynos.Menus.p" + window.pid, path: "/org/dynos/Menus", own: true, titles: [] })
        compositor.ask("/dynos menus", text => {
            let all
            try { all = JSON.parse(text) } catch (e) { return }
            const one = all.find(m => m.address === address)
            if (one && one.path) return menus.take(address, { service: one.service, path: one.path, titles: [] })
            if (one && one.xid) return menus.call(["com.canonical.AppMenu.Registrar", "/com/canonical/AppMenu/Registrar", "com.canonical.AppMenu.Registrar", "GetMenuForWindow", "u", one.xid],
                got => { if (got) menus.take(address, { service: got[0], path: got[1], titles: [] }) })
            menus.lookGtk(address)
        })
    }
    function take(address, entry) { put(address, entry); titles(address) }

    function lookGtk(address) {
        const window = compositor.windows.find(w => w.address === address), times = asked[address] || 0
        if (!window) return
        const office = /^(libreoffice|soffice)/i.test(window.class), name = office ? "" : window.class
        if (!office && !/^[A-Za-z_][\w-]*(\.[A-Za-z_][\w-]*)+$/.test(name)) return
        if (times >= (office ? 20 : 3)) return
        asked[address] = times + 1
        // LibreOffice has no name of its own on the bus, but its process is known. Its windows are numbered in the order they came.
        run(["sh", "-c", office
            ? 's=$(busctl --user list --unique --no-legend | awk -v p="$1" \'$2 == p {print $1}\'); for n in $s; do busctl --user --timeout=2 tree --list "$n" 2>/dev/null | sed -n "s|^\\(/org/libreoffice/window/[0-9]*\\)/menus/menubar$|$n \\1|p"; done'
            : 'busctl --user --timeout=2 --auto-start=no tree --list "$1" 2>/dev/null | sed -n "s|^\\(.*\\)/menus/menubar$|$1 \\1|p"', "sh", office ? window.pid : name], text => {
            const all = text.trim().split("\n").filter(l => l).map(l => l.split(" "))
            if (!all.length) return later.restart()
            const mine = menus.compositor.arrived.filter(a => { const w = menus.compositor.windows.find(one => one.address === a); return w && w.pid === window.pid })
            const sorted = all.sort((a, b) => a[1].length - b[1].length || (a[1] < b[1] ? -1 : 1)), at = sorted[Math.min(Math.max(0, mine.indexOf(address)), sorted.length - 1)]
            menus.take(address, { service: at[0], path: at[1] + "/menus/menubar", gtk: at[1], titles: [] })
        })
    }

    // The names in the bar. An app that is still starting has none yet: ask again.
    function titles(address) {
        items(found[address], null, all => {
            const entry = menus.found[address]
            if (!entry) return
            const named = all.filter(i => i.label && i.menu !== undefined).map(i => ({ title: i.label, menu: i.menu, opens: i.opens, entry: entry }))
            if (JSON.stringify(named.map(n => [n.title, n.menu])) !== JSON.stringify(entry.titles.map(n => [n.title, n.menu]))) menus.put(address, Object.assign({}, entry, { titles: named }))
            if (!named.length && (entry.tries = (entry.tries || 0) + 1) < 8) again.restart()
        })
    }
    Timer { id: again; interval: 500; onTriggered: menus.look() }

    // What a menu holds now. The app is told first that it opens: many fill it only then.
    function items(entry, title, done) {
        const finish = list => done(list.map(i => menus.live(entry, i)))
        if (entry.own) return call([entry.service, entry.path, "org.dynos.Menus", "All"], got => {
            const all = Read.own(got ? got[0] : "[]"), one = title ? all.find(m => m.label === title.title) : null
            finish(title ? one ? one.items : [] : all)
        })
        if (entry.gtk) {
            const read = () => menus.gtkAll(entry, [], [0], all => menus.call([entry.service, entry.gtk, "org.gtk.Actions", "DescribeAll"],
                got => finish(Read.gtk(all, got ? got[0] : {}, title ? title.menu : [0, 0]))))
            if (title && title.opens) return call([entry.service, entry.gtk, "org.gtk.Actions", "SetState", "sva{sv}", title.opens, "b", "true", 0], read)
            return read()
        }
        const id = title ? title.menu : 0, face = "com.canonical.dbusmenu"
        call([entry.service, entry.path, face, "AboutToShow", "i", id], () =>
            menus.call([entry.service, entry.path, face, "GetLayout", "iias", id, title ? -1 : 1, 0], got => finish(got ? Read.dbus(got[1]) : [])))
    }
    function gtkAll(entry, have, groups, done) {
        call([entry.service, entry.path, "org.gtk.Menus", "Start", "au", groups.length, ...groups], got => {
            const all = have.concat(got ? got[0] : []), more = got ? Read.gtkMissing(all) : []
            if (more.length && have.length < 4000) gtkAll(entry, all, more, done)
            else done(all)
        })
    }
    function live(entry, item) {
        if (item.items) item.items = item.items.map(i => live(entry, i))
        if (item.menu !== undefined && !(item.items && item.items.length)) item.load = done => menus.items(entry, item, done)
        if (item.act) item.run = () => menus.choose(entry, item.act)
        return item
    }
    function choose(entry, act) {
        if (entry.own) return call([entry.service, entry.path, "org.dynos.Menus", "Choose", "ss", act.id, JSON.stringify(act.value === undefined ? [] : [act.value])], () => {})
        if (entry.gtk) {
            const target = act.target === undefined ? [0] : [1, ...(typeof act.target === "boolean" ? ["b", act.target] : typeof act.target === "number" ? ["i", act.target] : ["s", act.target])]
            return call([entry.service, entry.gtk, "org.gtk.Actions", "Activate", "sava{sv}", act.name, ...target, 0], () => {})
        }
        call([entry.service, entry.path, "com.canonical.dbusmenu", "Event", "isvu", act.id, "clicked", "i", 0, 0], () => {})
    }
}
