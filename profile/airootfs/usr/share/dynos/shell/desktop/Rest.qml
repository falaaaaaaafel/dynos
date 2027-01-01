import QtQuick
import Quickshell.Io
import "Rest.js" as Rest

// An app whose windows nobody has touched for ten minutes is kept compressed (zram) until it is used again: once, and not while
// it works (lib/dynos/rest-app looks). What is in front stays as it is, and whoever comes back to an app stops it at once.
Item {
    id: rest
    required property var compositor
    property int after: 600000
    property string tool: "/usr/local/lib/dynos/rest-app"
    property var state: ({})
    property string now: ""              // the process that is being compressed

    function look(goOn) {
        const time = Date.now(), due = Rest.look(state, compositor.windows, compositor.active, time, after)
        if (now && !due.includes(now)) { now = ""; work.running = false }
        if (!goOn || work.running || !due.length) return
        now = due[0]
        work.command = ["nice", "-n", "19", tool, now].concat(Rest.used(state, time, after))
        work.running = true
    }
    Connections { target: rest.compositor; function onActiveChanged() { rest.look(false) } }
    Timer { interval: Math.min(60000, rest.after / 2); repeat: true; running: rest.compositor.windows.length > 0; onTriggered: rest.look(true) }
    Process {
        id: work
        onExited: code => {
            // 3: it works, or belongs to one that is used. It is asked again at the next look, after the others.
            if (rest.now && rest.state[rest.now]) code === 3 ? rest.state[rest.now].at = Date.now() - rest.after + 50000 : rest.state[rest.now].rested = true
            rest.now = ""
        }
    }
}
