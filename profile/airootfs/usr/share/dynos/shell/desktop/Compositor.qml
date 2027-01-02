pragma ComponentBehavior: Bound
import QtQuick
import Quickshell.Hyprland
import Quickshell.Io

// What is open and where, and everything the desktop asks of the compositor. It talks to its socket itself: a hyprctl
// for each question would start hundreds of programs an hour.
Item {
    id: compositor

    property var windows: []              // as `hyprctl clients -j`, the one used last comes first
    property string active: ""            // address of the window with the keyboard
    property var minimized: []            // addresses
    property var urgent: []               // addresses of those that asked for attention and have not had the keyboard since
    property var arrived: []              // addresses, in the order they were opened
    property var held: ({ keys: 0, at: 0 }) // the keys that were down at the last click with any, and when (hyprland.lua)
    readonly property var window: windows.find(w => w.address === active) || null
    readonly property var desktop: Hyprland.focusedWorkspace
    readonly property var monitor: Hyprland.focusedMonitor
    readonly property var here: windows.filter(w => desktop && w.workspace.id === desktop.id)

    signal said(string what, string about)                 // minimizing | minimized | restored | moved | dynio | menus | option | command
    signal reloaded()                                      // it has read its settings again: what was told to it is forgotten
    signal gone(string address)                            // closed: the next window may get the same address
    signal gesture(string name, string phase, real amount) // from /usr/share/dynos/hyprland.lua

    function ask(request, answered) {
        line.createObject(compositor, { request: request.length % 1023 ? request : request + " ", answered: answered || (() => {}) })
    }
    function tell(what) { ask("/dynos " + what, a => { if (a.trim() !== "ok") console.warn("dynos " + what + ": " + a) }) }
    function lua(code) { ask("/eval " + code, a => { if (a.trim() !== "ok") console.warn(code + ": " + a) }) }
    function dispatch(what) { lua("hl.dispatch(" + what + ")") }
    function text(s) { return '"' + String(s).replace(/[\\"]/g, "\\$&").replace(/\n/g, " ") + '"' }

    // Mission Control shows pictures of the windows of a screen, and the windows step aside for them (hyprland.lua).
    property bool away: false
    function hideWindows(yes, screen) { ask("/eval DYNOS_AWAY(" + yes + ", " + text(screen) + ")", a => { if (a.trim() === "ok") away = yes; else console.warn("windows stay: " + a) }) }

    function press(shortcut) { tell("press " + shortcut) }
    function raise(address) {           // not `focus`: an Item has a property of that name
        if (!address) return
        if (minimized.includes(address)) return tell("restore " + address)
        dispatch(`hl.dsp.focus({ window = "address:${address}" })`)
        dispatch(`hl.dsp.window.alter_zorder({ mode = "top", window = "address:${address}" })`)
    }
    function close(address) { dispatch(`hl.dsp.window.close({ window = "address:${address}" })`) }
    function kill(address) { dispatch(`hl.dsp.window.kill({ window = "address:${address}" })`) }
    function keep(address, above) { dispatch(`hl.dsp.window.pin({ action = "${above ? "enable" : "disable"}", window = "address:${address}" })`) } // above all others, and on every desktop
    function carry(address, display) { dispatch(`hl.dsp.window.move({ window = "address:${address}", monitor = ${text(display)} })`) }
    function show(desktop) { dispatch(`hl.dsp.focus({ workspace = ${typeof desktop === "number" ? desktop : text(desktop)} })`) }
    function move(address, desktop) { dispatch(`hl.dsp.window.move({ window = "address:${address}", workspace = ${desktop}, follow = false })`) }

    // What a window has around the app that the compositor counts as the window: a bar above, and room for the round corners.
    function around(tags) {
        let bar = 0, room = 0, row = 0
        for (const tag of tags || []) {
            const hit = /^(dynoshell-bar|dynos-room|dynos-row)-([0-9]{1,3})\*?$/.exec(tag)
            if (hit) hit[1] === "dynos-room" ? room = Number(hit[2]) : hit[1] === "dynos-row" ? row = Number(hit[2]) : bar = Number(hit[2])
        }
        return { side: room, top: bar || (row ? 0 : room), bar: bar, row: row }
    }
    // Parts of what the island and the Dock leave free: place("0x…", 0, 0, 0.5, 1) is the left half (dynos/PartLaw.hpp).
    function place(address, x, y, w, h) { tell(`part ${address} ${x} ${y} ${w} ${h}`) }
    function zoom(address) { tell(`part ${address} zoom`) }             // all of it, and back
    function placeBack(address) { ask(`/dynos part ${address} back`) }  // nothing when it is in no part

    // Goes on when no window lies at this point. That a window was moved is no event, so all of them are asked for.
    function bare(x, y, goOn) {
        const over = w => {
            const more = around(w.tags)
            return w.mapped && !w.hidden && w.workspace.name !== "special:hidden" && (w.pinned || w.workspace.id < 0 || desktop && w.workspace.id === desktop.id)
                && x >= w.at[0] - more.side && x < w.at[0] + w.size[0] + more.side && y >= w.at[1] - more.top && y < w.at[1] + w.size[1] + more.side
        }
        ask("j/clients", answer => { let all; try { all = JSON.parse(answer) } catch (e) { return } if (away || !all.some(over)) goOn() })
    }

    function heard(address) { if (urgent.includes(address)) urgent = urgent.filter(a => a !== address) }
    function refresh() { soon.restart() }
    Timer {
        id: soon
        interval: 40                      // events come in bursts
        onTriggered: compositor.ask("j/clients", answer => {
            let all
            try { all = JSON.parse(answer) } catch (e) { return later.restart() }
            all.forEach((w, i) => w.depth = i) // the compositor names the lowest first
            // Without a name it is a menu of an old app, or a window that says none: that one is only in the Dock when it was put away.
            all = all.filter(w => w.mapped && (w.class !== "" || w.workspace.name === "special:hidden")).sort((a, b) => a.focusHistoryID - b.focusHistoryID)
            compositor.minimized = all.filter(w => w.workspace.name === "special:hidden").map(w => w.address)
            compositor.windows = all
            const there = all.map(w => w.address)
            compositor.arrived = compositor.arrived.filter(a => there.includes(a)).concat(there.filter(a => !compositor.arrived.includes(a)).reverse())
        })
    }
    Timer { id: later; interval: 800; onTriggered: soon.restart() }
    Component.onCompleted: { Hyprland.refreshMonitors(); refresh() }
    // The Dock and the island take their part of the screen a moment after they come, or when a setting changes.
    function measure() { taken.restart() }
    Timer { id: taken; interval: 400; onTriggered: Hyprland.refreshMonitors() }

    readonly property var changes: ["openwindow", "closewindow", "movewindowv2", "activewindowv2", "windowtitlev2", "fullscreen", "pin", "changefloatingmode", "workspacev2", "configreloaded", "monitoraddedv2", "monitorremovedv2"]
    Connections {
        target: Hyprland
        function onRawEvent(event) {
            if (event.name === "activewindowv2") { compositor.active = event.data ? "0x" + event.data.replace(/^0x/, "") : ""; compositor.heard(compositor.active) }
            if (event.name === "urgent" && "0x" + event.data.replace(/^0x/, "") !== compositor.active) compositor.urgent = compositor.urgent.concat(["0x" + event.data.replace(/^0x/, "")])
            if (event.name === "configreloaded") compositor.reloaded()
            if (event.name === "closewindow") { compositor.gone("0x" + event.data.replace(/^0x/, "")); compositor.heard("0x" + event.data.replace(/^0x/, "")) }
            if (compositor.changes.includes(event.name)) compositor.refresh()
            else if (event.name === "openlayer" && event.data === "dynos-mission") compositor.away = true
            else if (event.name === "openlayer" && /^(dynos-dock|dynoshell)/.test(event.data)) compositor.measure()
            else if (event.name === "dynos") {
                const at = event.data.indexOf(",")
                const what = event.data.slice(0, at)
                compositor.said(what, event.data.slice(at + 1))
                if (what !== "option" && what !== "command") compositor.refresh()   // keys: no window changed
            } else if (event.name === "custom" && event.data.startsWith("dynos-gesture ")) {
                const [, name, phase, amount] = event.data.split(" ")
                compositor.gesture(name, phase, Number(amount) || 0)
            } else if (event.name === "custom" && event.data.startsWith("dynos-click ")) {
                const names = event.data.split(" ")
                compositor.held = { keys: (names.includes("option") ? Qt.AltModifier : 0) | (names.includes("command") ? Qt.ControlModifier : 0), at: Date.now() }
            }
        }
    }

    Component {
        id: line
        Socket {
            id: socket
            required property string request
            required property var answered
            property string answer: ""
            property bool sent: false
            path: Hyprland.requestSocketPath
            connected: true
            parser: SplitParser { splitMarker: ""; onRead: data => socket.answer += data }
            onConnectedChanged: {
                if (connected) { sent = true; write(request); flush() }
                else end()
            }
            // The compositor hangs up after its answer, and Quickshell calls that an error too.
            onError: sent ? Qt.callLater(end) : lost()
            property bool over: false
            function end() {
                if (over || !sent) return
                over = true
                answered(answer)
                destroy()
            }
            function lost() {
                if (over) return
                over = true
                console.warn("no answer to " + request.slice(0, 80))
                destroy()
            }
        }
    }
}
