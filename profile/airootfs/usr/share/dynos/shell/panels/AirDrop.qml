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
    property string wrong: ""
    property bool alone: false            // nobody for a while: how the other side is found

    function send(paths) { files = paths; apples = []; phones = []; steps = ({}); wrong = ""; without = ""; patience.restart(); show() }
    function step(id, what) { steps = Object.assign({}, steps, { [id]: what }) }
    // Without the one there is still the other: only when neither can look, it says why.
    property string without: ""
    function heard(line, quick) {
        let said
        try { said = JSON.parse(line) } catch (e) { return }
        if (said.error) { if (without) wrong = quick ? without : said.error; else without = said.error }
        else if (said.receivers) { if (quick) phones = said.receivers; else apples = said.receivers }
    }
    function give(id) {
        const now = steps[id]
        if (now && (now.state === "waits" || now.state === "goes" || now.state === "done")) return
        step(id, { state: "waits", part: 0, text: "Waiting…" })
        courier.createObject(drop, { to: id, command: id.startsWith("quick:") ? ["dynos-quickshare", "send", id.slice(6), people.find(p => p.id === id).name, ...files] : ["dynos-airdrop", "send", id, ...files] })
    }
    // "holiday.jpg", or "3 items"
    readonly property string things: files.length === 1 ? files[0].slice(files[0].lastIndexOf("/") + 1) : files.length + " items"

    buttons: [{ text: "Done", accent: true }]
    Timer { id: patience; interval: 6000; onRunningChanged: if (running) drop.alone = false; onTriggered: drop.alone = true }

    Process {
        command: ["dynos-airdrop", "browse"]
        running: drop.open
        stdinEnabled: true
        stdout: SplitParser { onRead: line => drop.heard(line, false) }
    }
    Process {
        command: ["dynos-quickshare", "browse"]
        running: drop.open
        stdinEnabled: true
        stdout: SplitParser { onRead: line => drop.heard(line, true) }
    }
    Component {
        id: courier
        Process {
            id: going
            required property string to
            property string last: ""
            running: true
            stdout: SplitParser {
                onRead: line => {
                    let said
                    try { said = JSON.parse(line) } catch (e) { return }
                    if (said.error) going.last = said.error
                    if (said.code) drop.step(going.to, { state: "waits", part: 0, text: "Code " + said.code })   // the phone shows it too
                    if (said.accepted) drop.step(going.to, { state: "goes", part: said.total > 0 ? said.sent / said.total : 0, text: "Sending…" })
                    if (said.done) drop.step(going.to, { state: "done", part: 1, text: "Sent" })
                }
            }
            onExited: code => {
                if (code !== 0) drop.step(going.to, { state: "no", part: 0, text: going.last.includes("declined") ? "Declined" : going.last ? "Not sent" : "Stopped" })
                if (code !== 0 && going.last && !going.last.includes("declined")) drop.wrong = going.last
                going.destroy()
            }
        }
    }

    Nearby { look: drop.desk.look; there: drop.open; things: drop.things; people: drop.people; steps: drop.steps; wrong: drop.wrong || (drop.alone && !drop.people.length && !drop.without.includes("installed") ? drop.without : ""); alone: drop.alone; onChosen: id => drop.give(id) }
}
