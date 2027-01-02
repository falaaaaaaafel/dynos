import QtQuick
import Quickshell
import Quickshell.Io
import "../dock/Loud.js" as Loud

// How loud one app is, for the wheel over its icon in the Dock. Nothing runs until the wheel turns: then the sounds are read once for the whole
// turn, and set one after the other, always to the newest wish.
Scope {
    id: sound
    property var app: null                // { id, pids, names }
    property var found: null              // [{ index, percent, muted }], null: not read yet
    property int percent: 0
    property int owed: 0                  // notches from before it was read
    property var wished: []               // commands that wait
    signal said(string id, string text)

    function turn(app_, steps) {
        if (!app || app.id !== app_.id) { app = app_; found = null; owed = 0; reader.running = false }
        fresh.restart()
        if (found) return set(steps)
        owed += steps
        if (!reader.running) reader.running = true
    }
    function set(steps) {
        if (!found.length) return said(app.id, "No sound")
        percent = Loud.after(percent, steps)
        said(app.id, percent + "%")
        wished = found.map(s => ["timeout", "5", "pactl", "set-sink-input-volume", String(s.index), percent + "%"])
        if (steps > 0) for (const s of found) if (s.muted) { s.muted = false; wished.push(["timeout", "5", "pactl", "set-sink-input-mute", String(s.index), "0"]) }
        next()
    }
    function next() { if (!setter.running && wished.length) { setter.command = wished.shift(); setter.running = true } }
    Timer { id: fresh; interval: 2000; onTriggered: { sound.found = null; sound.app = null } } // another program may have changed it since
    Process {
        id: reader
        command: ["timeout", "3", "pactl", "--format=json", "list", "sink-inputs"]
        environment: ({ LC_ALL: "C" })
        stdout: StdioCollector { id: all }
        onExited: code => {
            if (!sound.app) return
            sound.found = code === 0 ? Loud.of(all.text, sound.app) : []
            sound.percent = Math.max(0, ...sound.found.map(s => s.percent))
            const steps = sound.owed
            sound.owed = 0
            sound.set(steps)
        }
    }
    Process { id: setter; onExited: Qt.callLater(sound.next) }
}
