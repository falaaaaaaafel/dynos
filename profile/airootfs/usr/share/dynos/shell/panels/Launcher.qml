import QtQuick
import Quickshell
import Quickshell.Wayland
import "../launcher"
import "Reach.js" as Reach

// The window with all apps, exactly in the middle of the screen, and out of that point it comes.
Scope {
    id: scope
    required property var desk
    property bool open: false
    readonly property var whole: desk.screen ? { width: desk.screen.width, height: desk.screen.height } : { width: 1440, height: 900 }
    readonly property rect rest: { const w = Math.min(view.implicitWidth, whole.width - 80), h = Math.min(view.implicitHeight, whole.height - 160); return Qt.rect(Math.round((whole.width - w) / 2), Math.round((whole.height - h) / 2), w, h) }
    readonly property var area: Reach.panel({ left: rest.x, top: rest.y, right: rest.x + rest.width, bottom: rest.y + rest.height }, whole) // of the screen

    function toggle() { if (open) close(); else show() }
    // The icons are made once, and again only when there is another app: whoever opens it does not wait for them.
    property string known: ""
    function read() {
        const all = desk.apps.all.map(e => ({ id: e.id, name: e.name, source: desk.apps.iconOf(e.id), plate: !desk.apps.ours(e.id), about: [e.genericName, e.comment, ...e.keywords].join(" "), kind: [...e.categories].join(";") })), now = JSON.stringify(all)
        if (now !== known) { known = now; view.apps = all }
    }
    Timer { running: true; interval: 4000; onTriggered: scope.read() }
    function show() {
        read()
        view.morph.drop()                 // one that is still on its way back begins anew
        open = true
        view.opened()
    }
    function close() { open = false }
    function find(words) { view.search.text = words }

    Beside {
        screen: scope.desk.screen
        visible: scope.open
        hole: Qt.rect(scope.area.x, scope.area.y, scope.area.width, scope.area.height)
        WlrLayershell.namespace: "dynos-apps-beside"
        onClicked: scope.close()
    }
    PanelWindow {
        id: panel
        screen: scope.desk.screen
        anchors { top: true; left: true }
        margins { left: scope.area.x; top: scope.area.y }
        implicitWidth: scope.area.width
        implicitHeight: scope.area.height
        visible: scope.open || view.there
        mask: Region { width: scope.open ? panel.width : 0; height: scope.open ? panel.height : 0 }
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "dynos-apps"
        WlrLayershell.layer: WlrLayer.Overlay
        WlrLayershell.keyboardFocus: scope.open && !scope.desk.menus.open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: scope.close() }
        AppsView {
            id: view
            x: scope.rest.x - scope.area.x
            y: scope.rest.y - scope.area.y
            width: scope.rest.width
            height: scope.rest.height
            open: scope.open
            from: Qt.point(scope.whole.width / 2 - scope.rest.x, scope.whole.height / 2 - scope.rest.y)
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
                    { label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : [...kept.pinned, id] }], { x: x + scope.area.x, y: y + scope.area.y })
            }
        }
    }
}
