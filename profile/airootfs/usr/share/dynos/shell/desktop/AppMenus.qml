pragma ComponentBehavior: Bound
import QtQuick
import Quickshell.Io
import "../menus/AppMenus.js" as Read

// The menus that apps hand over. The compositor knows where those of a Wayland window are (packages/hyprland/dynos/WindowMenus.hpp),
// menu-registrar those of an X11 one, and our own apps answer for themselves (packages/apps/common/Menus.hpp). Everything goes
// through busctl, which every system has.
Item {
    id: menus
    required property var compositor
    property var found: ({})              // address: { service, path, window and app: where the actions of GTK are, own: ours, titles: [{ title, … }] }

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
        function onGone(address) { menus.forget(address) }
        function onActiveChanged() { menus.look() }
        function onWindowsChanged() { if (menus.unlisted) menus.look() }
    }
    function forget(address) { const rest = Object.assign({}, found); delete rest[address]; found = rest }

    property bool unlisted: false         // the window in front is not in the list yet: the compositor names it first, and lists it a moment later
    function look() {
        const address = compositor.active
        if (!address) return
        const window = compositor.windows.find(w => w.address === address)
        unlisted = !window
        if (!window) return
        if (found[address] && found[address].pid === window.pid) return titles(address)
        if (/^org\.dynos(-crafts)?\./.test(window.class)) return take(address, { pid: window.pid, service: "org.dynos.Menus.p" + window.pid, path: "/org/dynos/Menus", own: true, titles: [] })
        compositor.ask("/dynos menus", text => {
            let all
            try { all = JSON.parse(text) } catch (e) { return }
            const one = all.find(m => m.address === address)
            if (one && one.path) return menus.take(address, { pid: window.pid, service: one.service, path: one.path, window: one.window, app: one.app, mac: one.mac, titles: [] })
            if (one && one.xid) return menus.call(["com.canonical.AppMenu.Registrar", "/com/canonical/AppMenu/Registrar", "com.canonical.AppMenu.Registrar", "GetMenuForWindow", "u", one.xid],
                got => { if (got) menus.take(address, { pid: window.pid, service: got[0], path: got[1], titles: [] }) })
        })
    }
    function take(address, entry) { put(address, entry); titles(address) }

    // The names in the bar. An app that is still starting has none yet: ask again.
    function titles(address) {
        const asked = found[address]
        items(asked, null, all => {
            const entry = menus.found[address]
            if (!entry || entry.service !== asked.service || entry.path !== asked.path) return // of a window that is closed by now
            const named = all.filter(i => i.label && i.menu !== undefined).map(i => ({ title: i.label, menu: i.menu, opens: i.opens, entry: entry }))
            if (JSON.stringify(named.map(n => [n.title, n.menu])) !== JSON.stringify(entry.titles.map(n => [n.title, n.menu]))) menus.put(address, Object.assign({}, entry, { titles: named }))
            if (!named.length && (entry.tries = (entry.tries || 0) + 1) < 8) retry.restart()
        })
    }
    Timer { id: retry; interval: 500; onTriggered: menus.look() }
    // Somebody wants to see them now: also those of an app that took longer than that.
    function again() { const entry = found[compositor.active]; if (entry && !entry.titles.length) entry.tries = 0; look() }

    // What a menu holds now. The app is told first that it opens: many fill it only then.
    function items(entry, title, done) {
        const finish = list => done(list.map(i => menus.live(entry, i)))
        if (entry.own) return call([entry.service, entry.path, "org.dynos.Menus", "All"], got => {
            const all = Read.own(got ? got[0] : "[]"), one = title ? all.find(m => m.label === title.title) : null
            finish(title ? one ? one.items : [] : all)
        })
        if (entry.window || entry.app) {
            const read = () => menus.gtkAll(entry, [], [0], all => menus.states(entry, "win", {}, own => menus.states(entry, "app", own,
                states => finish(Read.gtk(all, states, title ? title.menu : [0, 0])))))
            if (title && title.opens) return act(entry, title.opens, "SetState", ["sva{sv}"], ["b", "true", 0], read)
            return read()
        }
        const id = title ? title.menu : 0, face = "com.canonical.dbusmenu"
        call([entry.service, entry.path, face, "AboutToShow", "i", id], () =>
            menus.call([entry.service, entry.path, face, "GetLayout", "iias", id, title ? -1 : 1, 0], got => finish(got ? Read.dbus(got[1], entry.mac) : [])))
    }
    // The actions of a window and those of its app are in two places: "win.save", "app.quit".
    function act(entry, name, what, kind, value, done) {
        const at = name.indexOf("."), path = name.slice(0, at) === "app" ? entry.app : entry.window
        if (path) call([entry.service, path, "org.gtk.Actions", what, ...kind, name.slice(at + 1), ...value], done)
        else done(null)
    }
    function states(entry, group, before, done) {
        const path = group === "app" ? entry.app : entry.window
        if (!path) return done(before)
        call([entry.service, path, "org.gtk.Actions", "DescribeAll"], got => {
            const all = Object.assign({}, before), these = got ? got[0] : {}
            for (const name in these) all[group + "." + name] = these[name]
            done(all)
        })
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
        if (entry.window || entry.app) {
            const target = act.target === undefined ? [0] : [1, ...(typeof act.target === "boolean" ? ["b", act.target] : typeof act.target === "number" ? ["i", act.target] : ["s", act.target])]
            return menus.act(entry, act.name, "Activate", ["sava{sv}"], [...target, 0], () => {})
        }
        call([entry.service, entry.path, "com.canonical.dbusmenu", "Event", "isvu", act.id, "clicked", "i", 0, 0], () => {})
    }
}
