import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Wayland
import "../dock"
import "../dock/Preview.js" as Law
import "Reach.js" as Reach

// The windows of an app over its icon in the Dock, when the pointer rests there. An idea of Tepi (MIT, R. Revaldo Vabiansyah). The pictures
// are taken when they are shown and given back when they are gone: each is a buffer as large as its window. The app in front
// keeps the keyboard.
Scope {
    id: panel
    required property var desk
    required property var iconAt          // id: where its icon is on the screen
    property real clear: 100              // from the edge of the screen to the lower side of the glass
    readonly property var kept: desk.settings.kept
    readonly property var compositor: desk.compositor
    readonly property bool open: view.open
    readonly property bool near: view.open && over.hovered // the pointer is on them, and the Dock stays as long
    property bool blocked: false          // something else is open over the Dock
    property string app: ""               // whose windows they are
    property string next: ""
    signal wantedAll(string id)

    readonly property bool may: kept.dockPreviews && !blocked && !desk.menus.open && !desk.mission.showing
    onMayChanged: if (!may) close()

    // The pointer is on this icon now, or on none.
    function point(id) {
        const can = id !== "" && may && desk.apps.windowsOf(id).length > 0
        next = can ? id : ""
        if (can && view.open && id === app) { dwell.stop(); leave.stop() }
        else if (can) { leave.stop(); dwell.interval = Law.waits(view.open); dwell.restart() }
        else { dwell.stop(); if (view.open) leave.restart() }
    }
    function close() { dwell.stop(); leave.stop(); next = ""; view.open = false }
    Timer { id: dwell; onTriggered: panel.show(panel.next) }
    Timer { id: leave; interval: Law.LEAVE; onTriggered: if (!over.hovered) panel.close() }

    function show(id) {
        const icon = id && may ? iconAt(id) : null
        if (!icon) return
        view.open = false
        app = id
        read()
        if (!view.windows.length) return
        const at = Law.place(icon, view.laid, kept.dockEdge, clear, whole, 52)
        view.x = at.x
        view.y = at.y
        view.from = icon
        view.open = true
    }
    function read() {
        view.windows = desk.apps.windowsOf(app).sort((a, b) => a.focusHistoryID - b.focusHistoryID).map(w => {
            const id = desk.apps.idOf(w), full = w.fullscreen > 1, edge = full ? { side: 0, top: 0, bar: 0 } : compositor.around(w.tags), top = Hyprland.toplevels.values.find(t => "0x" + t.address.replace(/^0x/, "") === w.address)
            return { address: w.address, title: w.title || desk.apps.nameOf(id), active: w.address === compositor.active, full: full, edge: edge, w: w.size[0] + 2 * edge.side, h: w.size[1] + edge.top + edge.side,
                put: compositor.minimized.includes(w.address), handle: top ? top.wayland : null, source: desk.apps.iconOf(id), plate: !desk.apps.ours(id) }
        })
    }
    // One that closes leaves the row, and the last one takes the row with it. Nothing of this is watched while it is closed.
    Connections {
        target: panel.compositor
        enabled: view.open
        function onWindowsChanged() {
            const left = panel.desk.apps.windowsOf(panel.app).map(w => w.address)
            if (!left.length) return panel.close()
            if (left.length === view.windows.length && view.windows.every(w => left.includes(w.address))) return
            const middle = view.x + view.width / 2
            panel.read()
            view.x = Law.place({ x: middle, y: view.y, width: 0, height: view.height }, view.laid, "bottom", panel.clear, panel.whole, 0).x
        }
    }

    readonly property var whole: desk.screen ? { width: desk.screen.width, height: desk.screen.height } : { width: 1440, height: 900 }
    readonly property var area: Reach.panel({ left: view.x, top: view.y, right: view.x + view.width, bottom: view.y + view.height }, whole)
    Stage {
        screen: panel.desk.screen
        area: panel.area
        open: view.open
        there: view.there
        keys: false
        takes: Qt.rect(view.x - panel.area.x, view.y - panel.area.y, view.width, view.height)
        WlrLayershell.namespace: "dynos-previews"
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane }
        Item {
            x: -panel.area.x
            y: -panel.area.y
            width: panel.whole.width
            height: panel.whole.height
            PreviewView {
                id: view
                look: panel.desk.look
                most: Math.min(1400, panel.whole.width - 40)
                dots: panel.devicePixelRatio || 1
                picture: ScreencopyView { property var handle: null; captureSource: handle; live: handle !== null && handle === view.lively }
                onPicked: address => { panel.close(); panel.desk.mission.leave(); panel.compositor.raise(address) }
                onClosed: address => panel.compositor.close(address)
                onWantedAll: { const id = panel.app; panel.close(); panel.wantedAll(id) }
                onThereChanged: if (!there) windows = []
                HoverHandler { id: over; onHoveredChanged: if (hovered) leave.stop(); else if (view.open) leave.restart() }
            }
        }
    }
}
