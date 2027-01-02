import QtQuick
import "../apps/quantum"

// The whole program with real shells, step by step, for window_test.cpp. A step waits until `when` is true, then acts.
QtObject {
    id: test
    property Main app: Main {}
    readonly property var room: app.windows[0].room
    property Component again: Component { Main {} }
    property var wrong: []
    property int count: 0
    property bool done: false
    property var kept: null

    function is(seen, wanted, what) {
        ++count
        if (JSON.stringify(seen) !== JSON.stringify(wanted)) wrong.push(what + ": " + JSON.stringify(seen) + ", wanted " + JSON.stringify(wanted))
    }
    function page(pane) { pane.term.selectAll(); const all = pane.term.selected; pane.term.selectNothing(); return all }
    function begun(pane) { return pane && pane.session && pane.session.running && /[$#]/.test(page(pane)) }

    readonly property var steps: [
        ["a window with a shell", () => app.windows.length === 1 && begun(room.pane), () => {
            is([room.tabs.length, room.tab.count, room.title], [1, 1, "Home"], "one tab, one pane")
            is(/^Home — \w+ — \d+×\d+$/.test(room.heading), true, "its title says the folder, the shell and the size: " + room.heading)
            room.run("tab"); room.run("right"); room.run("down")
        }],
        ["tabs and panes", () => begun(room.pane), () => {
            is([room.tabs.length, room.current, room.tab.count], [2, 1, 3], "a tab with three panes")
            room.run("close")
            is(room.tab.count, 2, "one pane less")
            room.run("previousPane")
            room.run("together")
            is(room.tab.together, true, "typing into all panes")
            room.pane.term.typed("echo to-all-$((40+2))\r")
            room.pane.session.write("echo to-all-$((40+2))\r")
        }],
        ["all panes hear it", () => Object.values(room.tab.panes).every(p => page(p).includes("to-all-42")), () => {
            room.run("together")
            room.pane.paste("one\ntwo")
            is(room.ask.there || room.ask.open, true, "several lines are asked about first")
            is(page(room.pane).includes("two"), false, "and not written before")
            room.ask.answer()
        }],
        ["the paste arrives", () => page(room.pane).includes("two"), () => {
            kept = room.pane.term.cell.height
            room.run("bigger")
            is(app.settings.all.size, 14, "one more")
        }],
        ["a bigger font", () => room.pane.term.cell.height > kept, () => {
            app.settings.saveProfile("Work", { size: 20, folder: "/", command: [] })
            room.run("profile", "Work")
        }],
        ["a profile", () => begun(room.pane), () => {
            is([room.pane.set.size, room.pane.session.here(), room.settings.size], [20, "/", 14], "the profile has its own size and folder")
            room.pane.session.write("printf '\\033]0;my title\\007'; sleep 1\r") // at its next prompt bash on Arch gives a title of its own
        }],
        ["a title of the program", () => room.pane.session.title === "my title", () => room.pane.session.write("printf '\\033]0;%s@%s:/\\007' $(id -un) $(uname -n)\r")],
        ["what a shell calls itself by habit is no title", () => room.pane.session.title === "/", () => {
            room.run("close")
            is(room.tabs.length, 2, "its tab is closed")
            room.run("reopen")
        }],
        ["the closed tab comes back", () => room.tabs.length === 3 && begun(room.pane), () => {
            is([room.tab.profile, room.pane.session.here()], ["Work", "/"], "as it was")
            kept = room.pane.session
            kept.write("KEPT=yes\r")
            room.tearOff(room.tab)
        }],
        ["a tab becomes a window", () => app.windows.length === 2 && app.windows[1].room.pane !== null, () => {
            const other = app.windows[1].room
            is([room.tabs.length, other.tabs.length, other.pane.session === kept, kept.running], [2, 1, true, true], "with the same shell")
            kept.write("echo $KEPT-$KEPT\r")
        }],
        ["that shell lives on", () => page(app.windows[1].room.pane).includes("yes-yes"), () => {
            const other = app.windows[1].room
            other.tearOff(other.tab)
            is([app.windows.length, other.tabs.length, other.pane && other.pane.session === kept], [2, 1, true], "the only tab of a window stays, and keeps its shell")
            other.pane.term.opened("file", "/odd #1?/a b.txt", 0, 0)
            app.save()
        }],
        ["all is written down", () => JSON.parse(desk.remembered("session", "[]")).length === 2, () => {
            const all = JSON.parse(desk.remembered("session", "[]"))
            is([all[0].tabs.length, all[0].tabs[1].tree.row, typeof all[0].tabs[1].tree.a.folder, all[1].tabs[0].profile], [2, true, "string", "Work"], "windows, tabs and panes")
            host.called("drop")
        }],
        ["the drop window", () => app.windows.some(w => w.drop && w.visible), () => { is(app.windows.length, 3, "one more"); host.called("drop") }],
        ["goes away", () => app.windows.some(w => w.drop && !w.visible), () => host.called("drop")],
        ["and is the same one again", () => app.windows.filter(w => w.drop && w.visible).length === 1 && app.windows.length === 3, () => app.windows[1].room.pane.session.write("sleep 60\r")],
        ["something runs", () => app.windows[1].room.busy().length === 1, () => {
            app.windows[1].close()
            is([app.windows.length, app.windows[1].room.ask.open], [3, true], "a window asks before it stops a program")
            app.windows[1].room.ask.answer()
        }],
        ["then it closes", () => app.windows.length === 2, () => { is(app.windows.some(w => w.room.pane && w.room.pane.session === kept), false, "with its shell") }],
        ["what is left is written down", () => JSON.parse(desk.remembered("session", "[]")).length === 1, () => {
            app.settings.set("restore", true)
            const next = again.createObject(test), one = next.windows[0].room
            is([next.windows.length, one.tabs.length, one.tabs[1].count], [1, 2, 2], "and opened again by the next start")
            next.windows[0].sure = true
            next.windows[0].close()
            const leaf = (folder, command) => ({ folder: folder, command: command }), tree = app.harmless({ tabs: [{ tree: { row: true, share: 0.5, a: leaf("/", ["ssh", "lab"]), b: leaf("/usr", ["update"]) }, name: "", profile: "" }], current: 0 }).tabs[0].tree
            is([tree.a, tree.b], [leaf("/", ["ssh", "lab"]), leaf("/usr", [])], "after a restart no command begins again by itself, but the way to a server")
            room.run("tab")
        }],
        ["a shell that goes elsewhere", () => begun(room.pane), () => room.pane.session.write("printf '\\033]7;file:///usr\\007'\r")], // as the shells of dynOS say after cd
        ["another folder is written down", () => desk.remembered("session", "[]").includes('"folder":"/usr"'), () => {}]
    ]
    property int step: 0
    property double since: Date.now()
    property Timer clock: Timer {
        interval: 20
        running: !test.done
        repeat: true
        onTriggered: {
            if (test.done) return
            const [name, when, then] = test.steps[test.step]
            if (!when()) {
                if (Date.now() - test.since < 8000) return
                test.wrong.push("“" + name + "” never came")
                test.done = true
                return
            }
            ++test.count
            ++test.step
            test.since = Date.now()
            then()
            if (test.step === test.steps.length) test.done = true
        }
    }
}
