import QtQuick
import Quickshell
import Quickshell.Io
import "../kit"
import "Facts.js" as Facts

// The sheets of the desktop: are you sure, Force Quit, the shortcuts, and About This Mac.
Scope {
    id: scope
    required property var desk

    // ---- shut down, restart, log out, empty the Trash ---------------------------------------------
    readonly property var acts: ({
        "restart": { title: "Restart this Mac?", text: "Apps are asked to save first.", word: "Restart", run: () => scope.leave(["systemctl", "reboot"]) },
        "shut down": { title: "Shut down this Mac?", text: "Apps are asked to save first.", word: "Shut Down", run: () => scope.leave(["systemctl", "poweroff"]) },
        "log out": { title: "Log out?", text: "Apps are asked to save first.", word: "Log Out", run: () => scope.leave(["hyprctl", "dispatch", "hl.dsp.exit()"]) },
        "empty the Trash": { title: "Empty the Trash?", text: "What is in it is gone for good. This cannot be undone.", word: "Empty Trash", run: () => { Quickshell.execDetached(["gio", "trash", "--empty"]); scope.desk.act.sound("trash-empty") } } })
    property string what: "restart"
    property var other: null              // of somebody else, like those above
    readonly property var asked: other || acts[what]
    readonly property bool ends: !other && what !== "empty the Trash" // the session: its windows may come back
    function ask(about) { other = null; what = about; again.on = desk.settings.kept.reopenWindows; question.show() }
    function sure(about) { other = about; question.show() }

    // Windows get time to ask about unsaved work; what is still open after that stays open, and nothing happens.
    function leave(command) {
        desk.settings.kept.reopenWindows = again.on
        desk.reopen.leave(again.on, () => {
            for (const w of desk.compositor.windows) desk.compositor.close(w.address)
            then = command
            tries = 0
            wait.restart()
        })
    }
    property var then: []
    property int tries: 0
    Timer {
        id: wait
        interval: 250
        onTriggered: {
            if (!scope.desk.compositor.windows.length) return Quickshell.execDetached(scope.then)
            if (++scope.tries < 120) wait.restart() // half a minute
            else scope.desk.reopen.stay()
        }
    }
    Sheet {
        id: question
        desk: scope.desk
        buttons: [{ text: "Cancel" }, { text: scope.asked.word, accent: true, run: scope.asked.run }]
        Column {
            width: 340
            padding: 24
            spacing: 6
            Text { width: 292; textFormat: Text.PlainText; text: scope.asked.title; color: scope.desk.look.text; wrapMode: Text.Wrap; font { family: scope.desk.look.font; pixelSize: 16; weight: Font.DemiBold } }
            Text { width: 292; textFormat: Text.PlainText; text: scope.asked.text; color: scope.desk.look.text; wrapMode: Text.Wrap; font { family: scope.desk.look.font; pixelSize: 13 } }
            Item { width: 1; height: 4; visible: scope.ends }
            TickBox { id: again; width: 292; visible: scope.ends; look: scope.desk.look; text: "Reopen windows when logging back in"; onToggled: value => on = value }
        }
    }

    // ---- Force Quit ------------------------------------------------------------------------------
    function forceQuit() { list.current = desk.apps.running[0] || ""; force.show() }
    Sheet {
        id: force
        desk: scope.desk
        buttons: [{ text: "Cancel" }, { text: "Force Quit", accent: true, run: () => { const id = list.current; if (id) for (const w of scope.desk.apps.windowsOf(id)) scope.desk.compositor.kill(w.address) } }]
        Column {
            width: 360
            padding: 20
            spacing: 10
            Text { width: 320; text: "Force Quit Apps"; color: scope.desk.look.text; font { family: scope.desk.look.font; pixelSize: 16; weight: Font.DemiBold } }
            Text { width: 320; text: "An app that no longer answers ends at once. What was not saved is lost."; color: scope.desk.look.text; wrapMode: Text.Wrap; font { family: scope.desk.look.font; pixelSize: 13 } }
            Column {
                id: list
                property string current: "" // its id: the last used app comes first, so their places change while this is open
                width: 320
                Repeater {
                    model: scope.desk.apps.running
                    SideRow { required property string modelData; choice: true; width: 320; look: scope.desk.look; text: scope.desk.apps.nameOf(modelData); picture: scope.desk.apps.iconOf(modelData); plate: !scope.desk.apps.ours(modelData); chosen: list.current === modelData; onClicked: list.current = modelData }
                }
            }
        }
    }

    // ---- Keyboard Shortcuts -----------------------------------------------------------------------
    function shortcuts() { keys.show() }
    Sheet {
        id: keys
        desk: scope.desk
        buttons: [{ text: "Close", accent: true }]
        ShortcutList { look: scope.desk.look }
    }

    // ---- About This Mac ---------------------------------------------------------------------------
    property var facts: ({})
    function about() { if (!mac.open) reader.running = true } // it is shown with all that it tells, and does not grow afterwards
    Process {
        id: reader
        command: ["bash", "-c", "cat /sys/class/dmi/id/product_name; sed -n 's/^model name.*: //p' /proc/cpuinfo | head -1; awk '/MemTotal/ {printf \"%d GB\\n\", $2/1048576+0.9}' /proc/meminfo; (. /etc/dynos-release; echo \"${VERSION:-}\"); uname -r; df -B1 --output=avail,size / | tail -1 | awk '{printf \"%.0f GB free of %.0f GB\\n\", $1/1e9, $2/1e9}'"]
        stdout: StdioCollector { onStreamFinished: { scope.facts = Facts.of(text.trim().split("\n")); mac.show() } }
    }
    Sheet {
        id: mac
        desk: scope.desk
        buttons: [{ text: "Close", accent: true }]
        Column {
            width: 360
            padding: 28
            spacing: 14
            Image { anchors.horizontalCenter: parent.horizontalCenter; width: 92; height: 92; sourceSize: Qt.size(276, 276); source: scope.desk.look.dark ? "../look/logo.svg" : "../look/logo-dark.svg" }
            Text { anchors.horizontalCenter: parent.horizontalCenter; text: "dynOS Newton"; color: scope.desk.look.text; font { family: scope.desk.look.font; pixelSize: 24; weight: Font.Bold } }
            Grid {
                columns: 2
                columnSpacing: 12
                rowSpacing: 6
                Repeater {
                    model: [].concat(...Object.entries(scope.facts))
                    Text { required property string modelData; required property int index; width: index % 2 ? 200 : 90; horizontalAlignment: index % 2 ? Text.AlignLeft : Text.AlignRight; textFormat: Text.PlainText; text: modelData; elide: Text.ElideRight; color: index % 2 ? scope.desk.look.quiet : scope.desk.look.text; font { family: scope.desk.look.font; pixelSize: 13; weight: index % 2 ? Font.Normal : Font.Medium } }
                }
            }
        }
    }
}
