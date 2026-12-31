import QtQuick
import Quickshell
import Quickshell.Io
import "../ground/Ground.js" as Ground

// The disks that somebody plugged in, as the desktop shows them. packages/hyprland/drives.c mounts them and says which there are.
Item {
    id: drives
    property var all: []                  // like dock/Stack.js fileOf, with `disk`: what kind it is, and `id`: how UDisks2 calls it

    function eject(disk) {
        Quickshell.execDetached(["sh", "-c", '/usr/lib/dynos/drives eject "$1" || notify-send -a Vault -i drive-removable-media "“$2” wasn’t ejected" "An app is still using it. Close the app, then try again."', "eject", disk.id, Ground.shownAs(disk.name)])
    }
    FileView {
        path: Quickshell.env("XDG_RUNTIME_DIR") + "/dynos-drives.json"
        watchChanges: true
        printErrors: false
        onFileChanged: reload()
        onLoaded: {
            let said
            try { said = JSON.parse(text()) } catch (e) { return } // it is being written
            const names = [], all = []
            for (const d of said) {
                const name = Ground.nameOfDisk(d.name, names)
                names.push(name)
                all.push({ name: name, url: "file://" + d.path.split("/").map(encodeURIComponent).join("/"), path: d.path, folder: true, time: 0, group: "disk", picture: "", disk: d.kind, id: d.id })
            }
            drives.all = all
        }
    }
}
