import QtQuick
import Quickshell.Io
import "../kit"

// Who is nearby, and what is on its way to them. dynos-airdrop finds Apple devices and dynos-quickshare Android phones, and they send;
// everything they say is a line of JSON. An id with quick: in front is one of the second.
Sheet {
    id: drop
    property var files: []                // paths
    property var apples: []               // [{ id, name }]
    property var phones: []
    readonly property var people: apples.concat(phones.map(p => ({ id: "quick:" + p.id, name: p.name })))
    property var steps: ({})              // id: { state: "waits" | "goes" | "done" | "no", part: 0 … 1, text }
    property var couriers: ({})           // id: the process that sends, while it does
    property string wrong: ""
    property bool alone: false            // nobody for a while: how the other side is found
    property bool turning: false          // AirDrop is being turned on

    // Why one of the two cannot look, "" while it does. Without the one there is still the other: only when neither can look, or
    // nobody turns up for a while, it says why. AirDrop that is off can be turned on here.
    property string noApple: ""
    property string noPhone: ""
    readonly property bool off: noApple.startsWith("AirDrop is off")
    readonly property string blind: turning ? "Turning AirDrop on. Wi-Fi comes back in a moment…" : noApple && (off || noPhone || (alone && !noApple.includes("installed"))) && !people.length ? noApple : ""

    // Without the name that D-Bus puts before the words
    function plain(error) { return error.replace(/^GDBus\.Error:[\w.]+: /, "") }

    function send(paths) {
        if (!open) { apples = []; phones = []; noApple = ""; noPhone = "" }   // who is nearby is only told when it changes
        files = paths; steps = ({}); couriers = ({}); wrong = ""; patience.restart(); show()
    }
    function step(id, what) { steps = Object.assign({}, steps, { [id]: what }) }
    function heard(line, quick) {
        let said
        try { said = JSON.parse(line) } catch (e) { return }
        if (said.error) { if (quick) noPhone = plain(said.error); else noApple = plain(said.error) }
        else if (said.receivers) { if (quick) { phones = said.receivers; noPhone = "" } else { apples = said.receivers; noApple = "" } }
    }
    function give(id) {
        const now = steps[id]
        if (now && now.state === "done") return
        // Once more on somebody who is asked or gets something stops it, as on a Mac. Not the second half of a double click, and
        // not Quick Share, which cannot be stopped from here.
        if (couriers[id]) { if (!id.startsWith("quick:") && Date.now() - couriers[id].since > 900) couriers[id].halt(); return }
        step(id, { state: "waits", part: 0, text: "Waiting…" })
        wrong = ""
        const going = courier.createObject(drop, { to: id, command: id.startsWith("quick:") ? ["dynos-quickshare", "send", id.slice(6), people.find(p => p.id === id).name, ...files] : ["dynos-airdrop", "send", id, ...files] })
        couriers = Object.assign({}, couriers, { [id]: going })
    }
    // "holiday.jpg", or "3 items"
    readonly property string things: files.length === 1 ? files[0].slice(files[0].lastIndexOf("/") + 1) : files.length + " items"

    buttons: off && !turning ? [{ text: "Turn On AirDrop", stays: true, run: () => { turning = true; turn.running = true } }, { text: "Done", accent: true }] : [{ text: "Done", accent: true }]
    Timer { id: patience; interval: 6000; onRunningChanged: if (running) drop.alone = false; onTriggered: drop.alone = true }

    // One that cannot look tries again while the window is open: Bluetooth comes back a moment after sleep, or somebody turns it on.
    component Lookout: Process {
        id: lookout
        property bool quick: false
        property bool rests: false
        running: drop.open && !rests
        stdinEnabled: true
        stdout: SplitParser { onRead: line => drop.heard(line, lookout.quick) }
        onExited: {
            if (!drop.open) return
            if (quick) drop.phones = []; else drop.apples = []
            rests = !(quick ? drop.noPhone : drop.noApple).includes("installed")
        }
        readonly property Timer again: Timer { interval: 3000; running: lookout.rests; onTriggered: lookout.rests = false }
    }
    Lookout { command: ["dynos-airdrop", "browse"] }
    Lookout { command: ["dynos-quickshare", "browse"]; quick: true }
    Process {
        id: turn
        command: ["dynos-airdrop", "on"]
        onExited: { drop.turning = false; drop.noApple = ""; patience.restart() }
    }
    Component {
        id: courier
        Process {
            id: going
            required property string to
            property string last: ""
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
                    if (said.error) going.last = plain(said.error)
                    if (going.halted || !going.shown) return
                    if (said.code) drop.step(going.to, { state: "waits", part: 0, text: "Code " + said.code })   // the phone shows it too
                    if (said.accepted) drop.step(going.to, { state: "goes", part: said.total > 0 ? said.sent / said.total : 0, text: "Sending…" })
                    if (said.done) drop.step(going.to, { state: "done", part: 1, text: "Sent" })
                }
            }
            onExited: code => {
                if (shown) {
                    if (code !== 0 && !halted) {
                        drop.step(to, { state: "no", part: 0, text: last.includes("declined") ? "Declined" : last ? "Not sent" : "Stopped" })
                        if (last && !last.includes("declined")) drop.wrong = last
                    }
                    const left = Object.assign({}, drop.couriers)
                    delete left[to]
                    drop.couriers = left
                }
                going.destroy()
            }
        }
    }

    Nearby { look: drop.desk.look; there: drop.open; things: drop.things; people: drop.people; steps: drop.steps; wrong: drop.wrong || drop.blind; alone: drop.alone; onChosen: id => drop.give(id) }
}
