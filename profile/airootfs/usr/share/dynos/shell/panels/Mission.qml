import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Wayland
import "../mission"
import "../physics"

// Mission Control over the whole screen. The windows in it are pictures from the compositor, which keeps the windows themselves
// out of sight for that time (DYNOS_AWAY in hyprland.lua). The bar and the Dock stay, and take clicks as always.
PanelWindow {
    id: panel
    required property var desk
    readonly property var compositor: desk.compositor
    readonly property alias shown: view.shown
    readonly property string showing: view.shown ? view.mode : "" // all, app or desktop

    screen: desk.screen
    anchors { top: true; bottom: true; left: true; right: true }
    visible: view.covering // from its first frame on it shows the windows where they are: the compositor hides them in that frame
    color: "transparent"
    property bool stood: false            // it was still there when it opened: the windows do not go by its first picture then, they are told
    Pulse { onLastChanged: if (!panel.stood) view.laid() }
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-mission"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: !view.shown ? WlrKeyboardFocus.None : view.mode === "desktop" ? WlrKeyboardFocus.OnDemand : WlrKeyboardFocus.Exclusive

    // The bar and the Dock take their clicks themselves; with the windows aside, the desktop too.
    mask: view.melting ? none : view.mode === "desktop" && view.shown ? rims : whole
    Region { id: none }
    Region {
        id: whole
        width: panel.width
        height: panel.height
        Region { intersection: Intersection.Subtract; width: panel.width; height: view.bar }
        Region { intersection: Intersection.Subtract; item: hole }
    }
    Region {
        id: rims
        Region { y: view.bar; width: 14; height: panel.height - view.bar }
        Region { x: panel.width - 14; y: view.bar; width: 14; height: panel.height - view.bar }
        Region { y: panel.height - 6; width: panel.width; height: 6 }
    }
    readonly property bool through: view.mode === "desktop" && view.shown && view.revealed
    onThroughChanged: compositor.lua("DYNOS_THROUGH(" + through + ")") // hidden windows would take the clicks
    function leave(mode) { if (view.shown && (!mode || view.mode === mode)) view.close() }
    readonly property var taken: compositor.monitor && compositor.monitor.lastIpcObject && compositor.monitor.lastIpcObject.reserved || [0, 52, 0, 90]
    // How far the desktop is behind the overview: its files are not a part of that and fade with the fingers.
    readonly property real behind: view.mode === "desktop" ? 0 : view.amount
    Item { id: hole; readonly property rect of: view.there ? panel.desk.dockAt : Qt.rect(0, 0, 0, 0); x: of.x; y: of.y; width: of.width; height: of.height }

    // What is there is taken once, when it opens: the windows move below while they are being looked at.
    function take(mode, id) {
        view.mode = mode
        view.app = mode === "app" ? id || desk.apps.active : ""
        if (view.windows.length) return
        Hyprland.refreshWorkspaces()
        update()
    }
    function update() {
        const at = screen, far = compositor.monitor
        if (!at || !far) return
        view.desktop = compositor.desktop ? compositor.desktop.id : 1
        view.windows = compositor.windows.filter(w => w.monitor === far.id && w.workspace.id > 0).map(w => {
            const id = desk.apps.idOf(w), full = w.fullscreen > 1, edge = full ? { side: 0, top: 0, bar: 0 } : compositor.around(w.tags), top = Hyprland.toplevels.values.find(t => "0x" + t.address.replace(/^0x/, "") === w.address)
            return { address: w.address, app: id, depth: w.depth, title: w.title, active: w.focusHistoryID === 0, full: full, edge: edge,
                x: w.at[0] - at.x - edge.side, y: w.at[1] - at.y - edge.top, w: w.size[0] + 2 * edge.side, h: w.size[1] + edge.top + edge.side,
                source: desk.apps.iconOf(id), plate: !desk.apps.ours(id), handle: top ? top.wayland : null, desktop: w.workspace.id }
        })
        const ids = Hyprland.workspaces.values.filter(w => w.id > 0 && w.monitor === far).map(w => w.id).concat([view.desktop])
        view.desktops = [...new Set(ids)].sort((a, b) => a - b).map((id, i) => ({ id: id, name: "Desktop " + (i + 1) }))
    }
    // The picture of a window is a buffer of its full size, for as long as it is here.
    function rest() { if (!view.there) view.windows = [] }
    function open(mode, id) { take(mode, id); view.open() }
    function toggle(mode) { if (view.shown && view.mode === mode) view.close(); else open(mode) }

    // Fingers: `amount` is how far they have moved, 1 is all the way. Up opens Mission Control, down the windows of the
    // app, spreading them the desktop; the other way closes each again.
    function gesture(name, phase, amount) {
        if (phase === "start") {
            from = view.there ? view.amount : 0
            opens = !view.shown
            way = 0
            past = []
            pinched = 0
            if (name !== "pinch" && !view.there) { take("all"); view.begin() } // the pictures are on their way before it is known which
        }
        else if (phase === "update") {
            if (!way) {
                if (Math.abs(amount) < 0.02) return
                if (name === "pinch" && amount < 0 && !view.shown) return void (pinched = amount)
                if (!view.shown) take(name === "pinch" ? "desktop" : amount > 0 ? "all" : "app")
                way = view.mode === "app" ? -1 : 1
            }
            view.hold(from + way * amount)
            const now = Date.now()
            past = past.concat([{ t: now, a: view.held }]).filter(p => now - p.t <= 60)
        } else if (!way) { if (pinched < -0.15) desk.act.apps(); else if (!view.shown) view.close() }
        else {
            // Where they would coast to in 0.25 s decides, as between desktops (dynos/Spaces.hpp): a quarter of the way is enough, so
            // a short flick is too. Fingers that had stopped have no speed.
            // Steps that waited for a busy desktop come all at once: the trackpad makes one in 8 ms, so they took at least that.
            const a = past[0], b = past[past.length - 1], took = b ? Math.max(b.t - a.t, 8 * (past.length - 1)) : 0, speed = took > 0 && Date.now() - b.t < 50 ? (b.a - a.a) / took * 1000 : 0
            if (view.held + speed * 0.25 > (opens ? 0.25 : 0.75)) view.open(speed); else view.close(speed)
        }
    }
    property real from: 0
    property int way: 0
    property bool opens: true             // it was closed when the fingers came
    property real pinched: 0              // fingers together, with nothing open: all apps
    property var past: []

    MissionView {
        id: view
        width: panel.screen ? panel.screen.width : 0    // the panel has no size before it is there, and the places need one
        height: panel.screen ? panel.screen.height : 0
        look: panel.desk.look
        wallpaper: panel.desk.settings.wallpaper
        bar: panel.taken[1]
        away: panel.compositor.away
        onCover: yes => { panel.stood = yes && panel.backingWindowVisible; if (!yes || panel.stood) panel.compositor.hideWindows(yes, panel.screen.name) }
        focus: true
        picture: ScreencopyView { property var handle: null; captureSource: handle }
        onFinished: { if (panel.compositor.away) panel.compositor.hideWindows(false, panel.screen.name); Qt.callLater(panel.rest) }
        onPicked: address => panel.compositor.raise(address)
        onDesktopPicked: id => panel.compositor.show(id)
        onDesktopWanted: { const last = Math.max(...desktops.map(d => d.id)); desktops = desktops.concat([{ id: last + 1, name: "Desktop " + (desktops.length + 1) }]) }
        onCarriedTo: (address, id) => panel.compositor.move(address, id)
        Keys.onEscapePressed: close()
    }
}
