import QtQuick
import Quickshell
import Quickshell.Io

// What apps say on their icon in the Dock: how many messages are unread, and how far they are with their work. The helper that
// takes their menus also hears this (packages/hyprland/menu-registrar.c).
Item {
    id: said
    property var badges: ({})             // id in small letters: { count, percent, urgent }
    signal urgent(string id)

    FileView {
        path: Quickshell.env("XDG_RUNTIME_DIR") + "/dynos-badges.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        onLoaded: {
            let all
            try { all = JSON.parse(text()) } catch (e) { return } // it is being written
            const now = {}
            for (const id in all) {
                now[id.toLowerCase()] = all[id]
                const was = said.badges[id.toLowerCase()]
                if (all[id].urgent && !(was && was.urgent)) said.urgent(id)
            }
            said.badges = now
        }
    }
}
