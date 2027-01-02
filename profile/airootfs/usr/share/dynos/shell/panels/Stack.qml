import QtQuick
import Qt.labs.folderlistmodel
import Quickshell
import Quickshell.Wayland
import "../dock"
import "../dock/Stack.js" as Files
import "Reach.js" as Reach
import "Under.js" as Under

// The Downloads of the Dock: a click beside them puts them away. The folder is watched all the time, so a download that is complete
// lands in the Dock. Every other folder there opens in the same panel, and is read only while it is open.
Scope {
    id: panel
    required property var desk
    readonly property var kept: desk.settings.kept
    property var what: null               // { id, title, folder, view, sort }, or { id, title, view, apps: [files] } for a group; null: the Downloads
    readonly property string downloads: desk.settings.home + "/Downloads"
    readonly property string folder: what ? what.folder || "" : downloads
    signal appChosen(string id)
    signal appMenu(string id, real x, real y)
    property var loaded: []               // of the Downloads
    property var others: []               // of another folder
    readonly property var files: what ? others : loaded
    property var comes: null              // where it opens, as soon as its folder is read
    readonly property string showing: view.open ? view.view + " " + files.length : ""
    readonly property bool there: comes !== null || view.there // from the click on, until the last file is back in the Dock
    signal landed()

    function toggle(tile, what_) {
        if (view.open) return close()
        what = what_ || null
        if (!what || what.apps) { others = what ? what.apps : []; view.from = tile; view.open = true }
        else { others = []; comes = tile; late.restart() }
    }
    function arrive() { late.stop(); if (comes) { view.from = comes; comes = null; view.open = true } } // its pane never changes its size while it opens
    function close() { comes = null; view.open = false }
    Timer { id: late; interval: 400; onTriggered: panel.arrive() } // a disk that sleeps, or a folder that is gone
    function menuAt(x, y) { return Under.open(view, x, y) } // on the screen
    function start(...command) { panel.close(); panel.desk.apps.run(command) }
    function openFolder() { start("dynos-vault", panel.folder) }
    function menuOf(file) {
        return [{ label: "Open", run: () => panel.start("xdg-open", file.path) },
            { label: "Show in Vault", run: () => panel.start("gdbus", "call", "--session", "--dest", "org.freedesktop.FileManager1", "--object-path", "/org/freedesktop/FileManager1", "--method", "org.freedesktop.FileManager1.ShowItems", JSON.stringify([file.url]), "") }, { line: true },
            { label: "Copy", run: () => Quickshell.execDetached(["wl-copy", "--type", "text/uri-list", file.url]) },
            { label: "Share with AirDrop…", run: () => { panel.close(); panel.desk.act.airdrop([file.path]) } }, { line: true },
            { label: "Move to Trash", run: () => Quickshell.execDetached(["gio", "trash", "--", file.path]) }]
    }

    FolderListModel {
        id: all
        folder: panel.urlOf(panel.downloads)
        showDirs: true
        showDotAndDotDot: false
        property var known: null          // the names there were
        function read() {
            if (status !== FolderListModel.Ready || view.carrying) return // a new list makes new pictures, and the end of a drag is told to the old one
            const files = []
            for (let i = 0; i < count; ++i) files.push(Files.fileOf(get(i, "fileName"), get(i, "fileUrl"), get(i, "filePath"), get(i, "fileIsDir"), new Date(get(i, "fileModified")).getTime()))
            panel.loaded = Files.sorted(files, panel.kept.downloadsSort)
            const names = panel.loaded.map(f => f.name)
            if (known && names.some(n => !known.includes(n))) panel.landed()
            known = names
        }
        onStatusChanged: read()
        onCountChanged: Qt.callLater(read)
        onDataChanged: Qt.callLater(read)
    }
    Connections { target: panel.kept; function onDownloadsSortChanged() { all.read() } }
    function urlOf(path) { return "file://" + path.split("/").map(encodeURIComponent).join("/") }
    Loader {
        id: own
        active: panel.folder !== "" && panel.what !== null && (panel.comes !== null || view.there)
        sourceComponent: FolderListModel {
            id: other
            folder: panel.urlOf(panel.folder)
            showDirs: true
            showDotAndDotDot: false
            sortField: panel.what && panel.what.sort === "added" ? FolderListModel.Time : panel.what && panel.what.sort === "kind" ? FolderListModel.Type : FolderListModel.Name
            function read() {
                if (status !== FolderListModel.Ready || view.carrying || !panel.what || String(folder) !== String(Qt.url(panel.urlOf(panel.folder)))) return
                const files = []
                for (let i = 0; i < Math.min(count, 500); ++i) files.push(Files.fileOf(get(i, "fileName"), get(i, "fileUrl"), get(i, "filePath"), get(i, "fileIsDir"), new Date(get(i, "fileModified")).getTime())) // nobody looks through more of them here
                panel.others = Files.sorted(files, panel.what.sort)
                panel.arrive()
            }
            onStatusChanged: read()
            onCountChanged: Qt.callLater(read)
        }
    }

    readonly property var whole: desk.screen ? { width: desk.screen.width, height: desk.screen.height } : { width: 1440, height: 900 }
    readonly property var area: Reach.panel(view.reach, whole)
    Beside {
        screen: panel.desk.screen
        visible: view.open && !view.carrying // whoever carries a file out of it has to reach the windows below
        hole: Qt.rect(panel.area.x, panel.area.y, panel.area.width, panel.area.height)
        WlrLayershell.namespace: "dynos-stack-beside"
        onClicked: panel.close()
    }
    Stage {
        screen: panel.desk.screen
        area: panel.area
        open: view.open && !view.carrying
        there: view.there
        keys: open && !panel.desk.menus.open
        WlrLayershell.namespace: "dynos-stack"
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: panel.close() }
        StackView {                       // the whole screen, of which the panel shows a part
            id: view
            x: -panel.area.x
            y: -panel.area.y
            width: panel.whole.width
            height: panel.whole.height
            look: panel.desk.look
            plain: panel.desk.plain
            files: panel.files
            title: panel.what ? panel.what.title : "Downloads"
            folder: panel.folder !== ""
            wanted: panel.what ? panel.what.view : panel.kept.downloadsView
            edge: panel.kept.dockEdge
            opacity: carrying ? 0 : 1
            onChosen: file => { if (file.app) { panel.close(); panel.appChosen(file.path) } else if (file.folder && !file.path.endsWith(".app")) panel.start("dynos-vault", file.path); else panel.start("xdg-open", file.path) }
            onFolderChosen: panel.openFolder()
            onCancelled: panel.close()
            onCarryingChanged: if (!carrying) { all.read(); if (own.item) own.item.read() }
            onMenuWanted: (file, x, y) => { if (file.app) return panel.appMenu(file.path, x, y); panel.desk.menus.screen = panel.desk.screen; panel.desk.menus.show("stack", panel.menuOf(file), { x: x, y: y }) }
        }
    }
}
