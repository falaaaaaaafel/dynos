import QtQuick
import Quickshell
import Quickshell.Wayland
import "../launcher"
import "../physics"
import "../physics/Newton.js" as Newton

// The window with all apps, in the middle of the screen. It comes up from the Dock. Its panel is no larger than it is: whatever moves
// on a panel makes the compositor draw all of it again, and the glass below, and of a whole screen that is too much for 60 pictures a
// second. A second panel, on which nothing ever moves, takes the clicks beside it.
Scope {
    id: scope
    required property var desk
    property bool open: false
    readonly property real room: 40       // for the shadow
    readonly property real most: desk.screen ? desk.screen.height : 900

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

    PanelWindow {
        screen: scope.desk.screen
        anchors { top: true; bottom: true; left: true; right: true }
        visible: scope.open
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "dynos-apps-beside"
        WlrLayershell.layer: WlrLayer.Top
        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: scope.close() }
    }
    Body { id: rise; size: 560; material: Newton.GLASS }
    PanelWindow {
        id: panel
        screen: scope.desk.screen
        anchors.top: true                     // and in the middle, from left to right
        margins.top: Math.round(Math.max(44, (scope.most - view.height) / 2 - 20) - scope.room)
        implicitWidth: Math.round(view.width) + 2 * scope.room
        implicitHeight: Math.round(view.height) + 2 * scope.room + 90 // it comes from 90 below
        visible: scope.open
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "dynos-apps"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: scope.open && !scope.desk.menus.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane; there: scope.open; follow: view.y }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: scope.close() }
        AppsView {
            id: view
            x: scope.room
            y: scope.room + rise.value
            width: Math.min(implicitWidth, (scope.desk.screen ? scope.desk.screen.width : 1440) - 80)
            height: Math.min(implicitHeight, scope.most - 160)
            look: scope.desk.look
            MouseArea { anchors.fill: parent; z: -1 } // a click on the pane is not one beside it
            onChosen: id => { scope.close(); scope.desk.apps.open(id) }
            onCancelled: scope.close()
            onMenuWanted: (id, x, y) => {
                const kept = scope.desk.settings.kept, pinned = kept.pinned.includes(id)
                scope.desk.menus.screen = panel.screen
                const entry = scope.desk.apps.entryOf(id), offers = entry ? [...entry.actions].map(a => ({ name: a.name, command: [...a.command], folder: entry.workingDirectory })) : [] // what the app itself offers, as a new window, or its removal
                scope.desk.menus.show("apps", [
                    { label: "Open", run: () => { scope.close(); scope.desk.apps.open(id) } }, { line: true },
                    ...offers.map(a => ({ label: a.name, run: () => { scope.close(); scope.desk.apps.run(a.command, a.folder) } })), ...(offers.length ? [{ line: true }] : []),
                    { label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : [...kept.pinned, id] }], { x: x + (panel.screen.width - panel.width) / 2, y: y + panel.margins.top })
            }
        }
    }
}
