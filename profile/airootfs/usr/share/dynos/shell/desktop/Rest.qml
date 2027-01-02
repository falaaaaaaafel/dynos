import QtQuick
import Quickshell.Io
import "Rest.js" as Rest

// An app whose windows nobody has touched for ten minutes is kept compressed (zram) until it is used again: once, and not while
// it works (lib/dynos/rest-app looks). What is in front stays as it is, and whoever comes back to an app stops it at once.
// Windows and the front say when they change; between that one timer waits for the next app whose turn it is, and for none no timer.
Item {
    id: rest
    required property var compositor
    property int after: 600000
    property int breath: 1000            // the change of a window comes first
    property string tool: "/usr/local/lib/dynos/rest-app"
    property var state: ({})
    property string now: ""              // the process that is being compressed

    function look(goOn) {
        const time = Date.now(), due = Rest.look(state, compositor.windows, compositor.active, time, after)
        if (now && !due.includes(now)) { now = ""; work.running = false }
        if (goOn && !work.running && due.length) {
            now = due[0]
            work.command = ["nice", "-n", "19", tool, now].concat(Rest.used(state, time, after))
            work.running = true
        }
        const wait = work.running ? -1 : Rest.wait(state, time, after) // it goes on when that one is done
        turn.stop()
        if (wait >= 0) { turn.interval = Math.max(breath, wait); turn.start() }
    }
    Connections {
        target: rest.compositor
        function onActiveChanged() { rest.look(false) }
        function onWindowsChanged() { rest.look(false) }
    }
    Component.onCompleted: look(false)
    Timer { id: turn; objectName: "turn"; onTriggered: rest.look(true) }
    Process {
        id: work
        objectName: "work"
        onExited: code => {
            const one = rest.now ? rest.state[rest.now] : null
            // 3: it works, or belongs to one that is used.
            if (one) code === 3 ? Rest.later(one, Date.now(), rest.after) : one.rested = true
            rest.now = ""
            Qt.callLater(rest.look, true)
        }
    }
}
