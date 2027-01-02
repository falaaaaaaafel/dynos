import QtQuick
import Quickshell
import Quickshell.Io
import "../ground/Ground.js" as Ground
import "DiskNews.js" as News

// The disks that somebody plugged in, as the desktop shows them. packages/hyprland/drives.c mounts them and says which there are.
Item {
    id: drives
    property var all: []                  // like dock/Stack.js fileOf, with `disk`: what kind it is, and `id`: how UDisks2 calls it
    property bool tells: false            // says when one comes, and when one may be unplugged
    property var known: null              // ids, of those that were there before
    signal opened(string path)

    function eject(disk) {
        const name = Ground.shownAs(disk.name)
        run(["/usr/lib/dynos/drives", "eject", disk.id], (code, text) => {
            if (code !== 0) run(["notify-send", "-a", "Vault", "-i", "drive-removable-media", "“" + name + "” wasn’t ejected", "An app is still using it. Close the app, then try again."])
            else if (tells) run(News.toast("“" + name + "” is safe to remove", "You can unplug it now."))
        })
    }
    // Its room is asked for first. The helper that waits for a button ends with the banner.
    function greet(disk) {
        run(["timeout", "3", "df", "--output=avail,size", "-B1", "--", disk.path], (code, text) =>
            run(News.greeting(Ground.shownAs(disk.name), code === 0 ? News.room(text) : ""), (code, text) => { if (text.trim() === "open") opened(disk.path); else if (text.trim() === "eject") eject(disk) }))
    }
    function run(command, done) { job.createObject(drives, { command: command, done: done || (() => {}) }).running = true }
    Component { id: job; Process { id: one; required property var done; stdout: StdioCollector { id: said } onExited: code => { done(code, said.text); destroy() } } }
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
            if (drives.tells) for (const d of News.fresh(drives.known, all)) drives.greet(d)
            drives.known = all.map(d => d.id)
        }
        onLoadFailed: if (drives.known === null) drives.known = [] // nothing was ever plugged in
    }
}
