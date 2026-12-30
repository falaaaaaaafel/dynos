import QtQuick
import Quickshell.Io
import "../kit"

// Who is nearby, and what is on its way to them. dynos-airdrop finds them and sends; everything it says is a line of JSON.
Sheet {
    id: drop
    property var files: []                // paths
    property var people: []               // [{ id, name }]
    property var steps: ({})              // id: { state: "waits" | "goes" | "done" | "no", part: 0 … 1, text }
    property string wrong: ""
    property bool alone: false            // nobody for a while: how the other side is found

    function send(paths) { files = paths; people = []; steps = ({}); wrong = ""; patience.restart(); show() }
    function step(id, what) { steps = Object.assign({}, steps, { [id]: what }) }
    function heard(line) {
        let said
        try { said = JSON.parse(line) } catch (e) { return }
        if (said.error) wrong = said.error
        else if (said.receivers) people = said.receivers
    }
    function give(id) {
        const now = steps[id]
        if (now && (now.state === "waits" || now.state === "goes" || now.state === "done")) return
        step(id, { state: "waits", part: 0, text: "Waiting…" })
        courier.createObject(drop, { to: id, command: ["dynos-airdrop", "send", id, ...files] })
    }
    // "holiday.jpg", or "3 items"
    readonly property string things: files.length === 1 ? files[0].slice(files[0].lastIndexOf("/") + 1) : files.length + " items"

    buttons: [{ text: "Done", accent: true }]
    Timer { id: patience; interval: 6000; onRunningChanged: if (running) drop.alone = false; onTriggered: drop.alone = true }

    Process {
        command: ["dynos-airdrop", "browse"]
        running: drop.open
        stdinEnabled: true
        stdout: SplitParser { onRead: line => drop.heard(line) }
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

    Nearby { look: drop.desk.look; there: drop.open; things: drop.things; people: drop.people; steps: drop.steps; wrong: drop.wrong; alone: drop.alone; onChosen: id => drop.give(id) }
}
