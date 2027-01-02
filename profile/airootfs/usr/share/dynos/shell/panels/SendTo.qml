import QtQuick
import Quickshell.Io
import "../kit"

// Who is nearby, and what is on its way to them. dynos-localsend finds phones and computers that have the LocalSend app, and
// dynos-quickshare Android phones without any app; they send, and everything they say is a line of JSON. An id with quick: in front is
// one of the second.
Sheet {
    id: drop
    property var files: []                // paths
    property var locals: []               // [{ id, name, kind, model }]
    property var phones: []               // [{ id, name }]
    readonly property var people: locals.map(p => ({ id: p.id, name: p.name, kind: ({ mobile: "Phone", web: "Browser", headless: "Server", server: "Server" })[p.kind] || "Computer" }))
        .concat(phones.map(p => ({ id: "quick:" + p.id, name: p.name, kind: "Quick Share" })))
    property var steps: ({})              // id: { state: "waits" | "goes" | "done" | "no", part: 0 … 1, text }
    property var couriers: ({})           // id: the process that sends, while it does
    property string wrong: ""
    property bool alone: false            // nobody for a while: how the other side is found
    property bool turning: false          // LocalSend is being turned on

    // Why one of the two cannot look, "" while it does. Without the one there is still the other: only when neither can look, or
    // nobody turns up for a while, it says why. LocalSend that is off can be turned on here.
    property string noLocal: ""
    property string noPhone: ""
    readonly property bool without: noLocal.includes("installed")    // then there is Quick Share alone, and nobody is told to open LocalSend
    readonly property bool off: noLocal !== "" && !without
    readonly property string blind: turning ? "Turning LocalSend on…" : people.length ? "" : off ? noLocal : without ? noPhone : ""

    // Without the name that D-Bus puts before the words
    function plain(error) { return error.replace(/^GDBus\.Error:[\w.]+: /, "") }

    function send(paths) {
        if (!open) { locals = []; phones = []; noLocal = ""; noPhone = "" }   // who is nearby is only told when it changes
        files = paths; steps = ({}); couriers = ({}); wrong = ""; patience.restart(); show()
    }
    function step(id, what) { steps = Object.assign({}, steps, { [id]: what }) }
    function heard(line, quick) {
        let said
        try { said = JSON.parse(line) } catch (e) { return }
        if (said.error) { if (quick) noPhone = plain(said.error); else noLocal = plain(said.error) }
        else if (said.receivers) { if (quick) { phones = said.receivers; noPhone = "" } else { locals = said.receivers; noLocal = "" } }
    }
    function give(id) {
        const now = steps[id]
        if (now && now.state === "done") return
        // Once more on somebody who is asked or gets something stops it, as on a Mac. Not the second half of a double click, and
        // not Quick Share, which cannot be stopped from here.
        if (couriers[id]) { if (!id.startsWith("quick:") && Date.now() - couriers[id].since > 900) couriers[id].halt(); return }
        step(id, { state: "waits", part: 0, text: "Waiting…" })
        wrong = ""
        const going = courier.createObject(drop, { to: id, command: id.startsWith("quick:") ? ["dynos-quickshare", "send", id.slice(6), people.find(p => p.id === id).name, ...files] : ["dynos-localsend", "send", id, people.find(p => p.id === id).name, ...files] })
        couriers = Object.assign({}, couriers, { [id]: going })
    }
    // "holiday.jpg", or "3 items"
    readonly property string things: files.length === 1 ? files[0].slice(files[0].lastIndexOf("/") + 1) : files.length + " items"

    buttons: off && !turning ? [{ text: "Turn On LocalSend", stays: true, run: () => { turning = true; turn.running = true } }, { text: "Done", accent: true }] : [{ text: "Done", accent: true }]
    Timer { id: patience; interval: 6000; onRunningChanged: if (running) drop.alone = false; onTriggered: drop.alone = true }

    // One that cannot look tries again while the window is open: the network comes back a moment after sleep, or somebody turns it on.
    component Lookout: Process {
        id: lookout
        property bool quick: false
        property bool rests: false
        running: drop.open && !rests
        stdinEnabled: true
        stdout: SplitParser { onRead: line => drop.heard(line, lookout.quick) }
        onExited: {
            if (!drop.open) return
            if (quick) drop.phones = []; else { drop.locals = []; }
            rests = !(quick ? drop.noPhone : drop.noLocal).includes("installed")
        }
        readonly property Timer again: Timer { interval: 3000; running: lookout.rests; onTriggered: lookout.rests = false }
    }
    Lookout { command: ["sh", "-c", `command -v dynos-localsend > /dev/null && exec dynos-localsend browse; echo '{"error": "LocalSend is not installed."}'`] }
    Lookout { command: ["dynos-quickshare", "browse"]; quick: true }
    Process {
        id: turn
        command: ["dynos-localsend", "on"]
        onExited: { drop.turning = false; drop.noLocal = ""; patience.restart() }
    }
    Component {
        id: courier
        Process {
            id: going
            required property string to
            property string last: ""
            property string why: ""       // "declined", "stopped": what the person on the other side did
            property bool halted: false
            readonly property real since: Date.now()
            // Of a window that was opened anew since, nothing is shown there
            readonly property bool shown: drop.couriers[to] === going
            function halt() { halted = true; running = false; drop.step(to, { state: "no", part: 0, text: "Canceled" }) }
            running: true
            stdout: SplitParser {
                onRead: line => {
                    let said
                    try { said = JSON.parse(line) } catch (e) { return }
                    if (said.error) { going.last = plain(said.error); going.why = said.why || (said.error.includes("declined") ? "declined" : "") }
                    if (going.halted || !going.shown) return
                    if (said.code) drop.step(going.to, { state: "waits", part: 0, text: "Code " + said.code })   // the phone shows it too
                    if (said.accepted) drop.step(going.to, { state: "goes", part: said.total > 0 ? said.sent / said.total : 0, text: "Sending…" })
                    if (said.done) drop.step(going.to, { state: "done", part: 1, text: "Sent" })
                }
            }
            onExited: code => {
                if (shown) {
                    if (code !== 0 && !halted) {
                        drop.step(to, { state: "no", part: 0, text: why === "declined" ? "Declined" : why === "stopped" ? "Stopped there" : "Not sent" })
                        if (last && !why) drop.wrong = last
                    }
                    const left = Object.assign({}, drop.couriers)
                    delete left[to]
                    drop.couriers = left
                }
                going.destroy()
            }
        }
    }

    Nearby { look: drop.desk.look; there: drop.open; things: drop.things; people: drop.people; steps: drop.steps; wrong: drop.wrong || drop.blind; alone: drop.alone; without: drop.without; onChosen: id => drop.give(id) }
}
