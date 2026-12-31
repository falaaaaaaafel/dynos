import QtQuick
import Quickshell
import Quickshell.Wayland
import "../launcher"
import "../physics"
import "../physics/Newton.js" as Newton

// The window with all apps, in the middle of the screen. It comes up from the Dock.
PanelWindow {
    id: panel
    required property var desk
    property bool open: false

    function toggle() { if (open) close(); else show() }
    function show() {
        view.apps = desk.apps.all.map(e => ({ id: e.id, name: e.name, source: desk.apps.iconOf(e.id), plate: !desk.apps.ours(e.id), about: [e.genericName, e.comment, ...e.keywords].join(" "), kind: [...e.categories].join(";") }))
        open = true
        rise.jump(90)
        rise.goal = 0
        view.opened()
    }
    function close() { open = false }
    function find(words) { view.search.text = words }

    screen: desk.screen
    anchors { top: true; bottom: true; left: true; right: true }
    visible: open
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-apps"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: open && !desk.menus.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    BackgroundEffect.blurRegion: GlassArea { pane: view.pane; there: panel.open; follow: view.y }

    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: panel.close() }
    Body { id: rise; size: 560; material: Newton.GLASS }
    AppsView {
        id: view
        anchors.horizontalCenter: parent.horizontalCenter
        y: Math.max(44, (parent.height - height) / 2 - 20) + rise.value
        width: Math.min(implicitWidth, parent.width - 80)
        height: Math.min(implicitHeight, parent.height - 160)
        look: panel.desk.look
        MouseArea { anchors.fill: parent; z: -1 } // a click on the pane is not one beside it
        onChosen: id => { panel.close(); panel.desk.apps.open(id) }
        onCancelled: panel.close()
        onMenuWanted: (id, x, y) => {
            const kept = panel.desk.settings.kept, pinned = kept.pinned.includes(id)
            panel.desk.menus.screen = panel.screen
            const entry = panel.desk.apps.entryOf(id), offers = entry ? [...entry.actions].map(a => ({ name: a.name, command: [...a.command], folder: entry.workingDirectory })) : [] // what the app itself offers, as a new window, or its removal
            panel.desk.menus.show("apps", [
                { label: "Open", run: () => { panel.close(); panel.desk.apps.open(id) } }, { line: true },
                ...offers.map(a => ({ label: a.name, run: () => { panel.close(); panel.desk.apps.run(a.command, a.folder) } })), ...(offers.length ? [{ line: true }] : []),
                { label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : [...kept.pinned, id] }], { x: x, y: y })
        }
    }
}
