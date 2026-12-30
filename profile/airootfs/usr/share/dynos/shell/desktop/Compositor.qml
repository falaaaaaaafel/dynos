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
    property var arrived: []              // addresses, in the order they were opened
    readonly property var window: windows.find(w => w.address === active) || null
    readonly property var desktop: Hyprland.focusedWorkspace
    readonly property var monitor: Hyprland.focusedMonitor
    readonly property var here: windows.filter(w => desktop && w.workspace.id === desktop.id)

    signal said(string what, string about)                 // minimizing | minimized | restored | dynio | menus | option | command
    signal gesture(string name, string phase, real amount) // from /usr/share/dynos/hyprland.lua

    function ask(request, answered) {
        line.createObject(compositor, { request: request.length % 1023 ? request : request + " ", answered: answered || (() => {}) })
    }
    function tell(what) { ask("/dynos " + what, a => { if (a.trim() !== "ok") console.warn("dynos " + what + ": " + a) }) }
    function lua(code) { ask("/eval " + code, a => { if (a.trim() !== "ok") console.warn(code + ": " + a) }) }
    function dispatch(what) { lua("hl.dispatch(" + what + ")") }
    function text(s) { return '"' + String(s).replace(/[\\"]/g, "\\$&").replace(/\n/g, " ") + '"' }

    function press(shortcut) { tell("press " + shortcut) }
    function raise(address) {           // not `focus`: an Item has a property of that name
        if (!address) return
        if (minimized.includes(address)) return tell("restore " + address)
        dispatch(`hl.dsp.focus({ window = "address:${address}" })`)
        dispatch(`hl.dsp.window.alter_zorder({ mode = "top", window = "address:${address}" })`)
    }
    function close(address) { dispatch(`hl.dsp.window.close({ window = "address:${address}" })`) }
    function kill(address) { dispatch(`hl.dsp.window.kill({ window = "address:${address}" })`) }
    function show(desktop) { dispatch(`hl.dsp.focus({ workspace = ${typeof desktop === "number" ? desktop : text(desktop)} })`) }
    function move(address, desktop) { dispatch(`hl.dsp.window.move({ window = "address:${address}", workspace = ${desktop}, follow = false })`) }

    // What a window has around the app that the compositor counts as the window: a bar above, and room for the round corners.
    function around(tags) {
        let bar = 0, room = 0
        for (const tag of tags || []) {
            const hit = /^(dynoshell-bar|dynos-room)-([0-9]{1,3})\*?$/.exec(tag)
            if (hit) hit[1] === "dynos-room" ? room = Number(hit[2]) : bar = Number(hit[2])
        }
        return { side: room, top: bar || room, bar: bar }
    }
    // On the work area of its screen, as parts of it: place("0x…", 0, 0, 0.5, 1) is the left half.
    function place(address, x, y, w, h) {
        const win = windows.find(one => one.address === address), at = win && Hyprland.monitors.values.find(m => m.id === win.monitor)
        if (!at) return
        const free = at.lastIpcObject.reserved || [0, 0, 0, 0], gap = 6
        const left = at.x + free[0] + gap, top = at.y + free[1] + gap
        const wide = at.width / at.scale - free[0] - free[2] - gap, high = at.height / at.scale - free[1] - free[3] - gap
        const who = `window = "address:${address}"`, edge = around(win.tags)
        if (!win.floating) dispatch(`hl.dsp.window.float({ ${who}, action = "enable" })`)
        dispatch(`hl.dsp.window.resize({ ${who}, x = ${Math.round(wide * w - gap - 2 * edge.side)}, y = ${Math.round(high * h - gap - edge.top - edge.side)}, relative = false })`)
        dispatch(`hl.dsp.window.move({ ${who}, x = ${Math.round(left + wide * x + edge.side)}, y = ${Math.round(top + high * y + edge.top)}, relative = false })`)
    }

    function refresh() { soon.restart() }
    Timer {
        id: soon
        interval: 40                      // events come in bursts
        onTriggered: compositor.ask("j/clients", answer => {
            let all
            try { all = JSON.parse(answer) } catch (e) { return later.restart() }
            all = all.filter(w => w.mapped && w.class !== "").sort((a, b) => a.focusHistoryID - b.focusHistoryID)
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

    readonly property var changes: ["openwindow", "closewindow", "movewindowv2", "activewindowv2", "windowtitlev2", "fullscreen", "changefloatingmode", "workspacev2", "configreloaded", "monitoraddedv2", "monitorremovedv2"]
    Connections {
        target: Hyprland
        function onRawEvent(event) {
            if (event.name === "activewindowv2") compositor.active = event.data ? "0x" + event.data.replace(/^0x/, "") : ""
            if (compositor.changes.includes(event.name)) compositor.refresh()
            else if (event.name === "openlayer" && /^(dynos-dock|dynoshell)/.test(event.data)) compositor.measure()
            else if (event.name === "dynos") {
                const at = event.data.indexOf(",")
                const what = event.data.slice(0, at)
                compositor.said(what, event.data.slice(at + 1))
                if (what !== "option" && what !== "command") compositor.refresh()   // keys: no window changed
            } else if (event.name === "custom" && event.data.startsWith("dynos-gesture ")) {
                const [, name, phase, amount] = event.data.split(" ")
                compositor.gesture(name, phase, Number(amount) || 0)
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
