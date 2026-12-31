import QtQuick
import Qt.labs.folderlistmodel
import Quickshell
import Quickshell.Wayland
import "../dock"
import "../dock/Stack.js" as Files
import "Reach.js" as Reach

// The Downloads of the Dock: a click beside them puts them away. The folder is watched all the time, so a download that is complete
// lands in the Dock.
Scope {
    id: panel
    required property var desk
    readonly property var kept: desk.settings.kept
    readonly property string folder: desk.settings.home + "/Downloads"
    property var files: []
    readonly property string showing: view.open ? view.view + " " + files.length : ""
    signal landed()

    function toggle(tile) { if (view.open) close(); else { view.from = tile; view.open = true } }
    function close() { view.open = false }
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
        folder: "file://" + panel.folder.split("/").map(encodeURIComponent).join("/")
        showDirs: true
        showDotAndDotDot: false
        property var known: null          // the names there were
        function read() {
            if (status !== FolderListModel.Ready || view.carrying) return // a new list makes new pictures, and the end of a drag is told to the old one
            const files = []
            for (let i = 0; i < count; ++i) files.push(Files.fileOf(get(i, "fileName"), get(i, "fileUrl"), get(i, "filePath"), get(i, "fileIsDir"), new Date(get(i, "fileModified")).getTime()))
            panel.files = Files.sorted(files, panel.kept.downloadsSort)
            const names = panel.files.map(f => f.name)
            if (known && names.some(n => !known.includes(n))) panel.landed()
            known = names
        }
        onStatusChanged: read()
        onCountChanged: Qt.callLater(read)
        onDataChanged: Qt.callLater(read)
    }
    Connections { target: panel.kept; function onDownloadsSortChanged() { all.read() } }

    readonly property var whole: desk.screen ? { width: desk.screen.width, height: desk.screen.height } : { width: 1440, height: 900 }
    readonly property var area: Reach.panel(view.reach, whole)
    Beside {
        screen: panel.desk.screen
        visible: view.open && !view.carrying // whoever carries a file out of it has to reach the windows below
        hole: Qt.rect(panel.area.x, panel.area.y, panel.area.width, panel.area.height)
        WlrLayershell.namespace: "dynos-stack-beside"
        onClicked: panel.close()
    }
    PanelWindow {
        id: small
        screen: panel.desk.screen
        anchors { top: true; left: true }
        margins { left: panel.area.x; top: panel.area.y }
        implicitWidth: panel.area.width
        implicitHeight: panel.area.height
        visible: view.there
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        mask: Region { item: view.carrying || !view.open ? null : ground }
        WlrLayershell.namespace: "dynos-stack"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: view.open && !view.carrying && !panel.desk.menus.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane; there: view.open }

        MouseArea { id: ground; anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: panel.close() }
        StackView {                       // the whole screen, of which the panel shows a part
            id: view
            x: -panel.area.x
            y: -panel.area.y
            width: panel.whole.width
            height: panel.whole.height
            look: panel.desk.look
            plain: panel.desk.plain
            files: panel.files
            title: "Downloads"
            wanted: panel.kept.downloadsView
            edge: panel.kept.dockEdge
            opacity: carrying ? 0 : 1
            onChosen: file => { if (file.folder && !file.path.endsWith(".app")) panel.start("dynos-vault", file.path); else panel.start("xdg-open", file.path) }
            onFolderChosen: panel.openFolder()
            onCancelled: panel.close()
            onCarryingChanged: if (!carrying) all.read()
            onMenuWanted: (file, x, y) => { panel.desk.menus.screen = panel.desk.screen; panel.desk.menus.show("stack", panel.menuOf(file), { x: x, y: y }) }
        }
    }
}
