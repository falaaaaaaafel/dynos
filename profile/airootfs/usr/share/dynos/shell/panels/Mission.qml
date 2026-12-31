import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Wayland
import "../ground"
import "../mission"

// Mission Control over the whole screen. The windows in it are live pictures from the compositor.
PanelWindow {
    id: panel
    required property var desk
    readonly property var compositor: desk.compositor
    property string app: ""               // mode "app": whose windows
    readonly property alias shown: view.shown
    readonly property string showing: view.shown ? view.mode : "" // all, app or desktop

    screen: desk.screen
    anchors { top: true; bottom: true; left: true; right: true }
    visible: view.there
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-mission"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: view.shown ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None

    // What is there is taken once, when it opens: the windows move below while they are being looked at.
    function take(mode, id) {
        Hyprland.refreshWorkspaces()
        view.mode = mode
        app = mode === "app" ? id || desk.apps.active : ""
        update()
    }
    function update() {
        const at = screen, far = compositor.monitor
        if (!at || !far) return
        view.desktop = compositor.desktop ? compositor.desktop.id : 1
        view.windows = compositor.windows.filter(w => w.monitor === far.id && w.workspace.id > 0 && (!app || desk.apps.idOf(w) === app)).map(w => {
            const id = desk.apps.idOf(w), full = w.fullscreen > 0, edge = full ? { side: 0, top: 0, bar: 0 } : compositor.around(w.tags), top = Hyprland.toplevels.values.find(t => "0x" + t.address.replace(/^0x/, "") === w.address)
            return { address: w.address, title: w.title, active: w.focusHistoryID === 0, full: full, edge: edge,
                x: w.at[0] - at.x - edge.side, y: w.at[1] - at.y - edge.top, w: w.size[0] + 2 * edge.side, h: w.size[1] + edge.top + edge.side,
                source: desk.apps.iconOf(id), plate: !desk.apps.ours(id), handle: top ? top.wayland : null, desktop: app ? view.desktop : w.workspace.id }
        })
        const ids = Hyprland.workspaces.values.filter(w => w.id > 0 && w.monitor === far).map(w => w.id).concat([view.desktop])
        view.desktops = [...new Set(ids)].sort((a, b) => a - b).map((id, i) => ({ id: id, name: "Desktop " + (i + 1) }))
    }
    // The picture of a window is two buffers of its full size, for as long as it is here.
    function rest() { if (!view.there) view.windows = [] }
    function open(mode, id) { take(mode, id); view.open() }
    function toggle(mode) { if (view.shown && view.mode === mode) view.close(); else open(mode) }

    // Fingers: `amount` is how far they have moved, 1 is all the way. Up opens Mission Control, down the windows of the
    // app, spreading them the desktop; the other way closes each again.
    function gesture(name, phase, amount) {
        if (phase === "start") { from = view.there ? view.amount : 0; opens = !view.shown; way = 0; past = []; pinched = 0 }
        else if (phase === "update") {
            if (!way) {
                if (Math.abs(amount) < 0.02) return
                if (name === "pinch" && amount < 0 && !view.shown) return void (pinched = amount)
                if (!view.shown) take(name === "pinch" ? "desktop" : amount > 0 ? "all" : "app")
                way = view.mode === "app" ? -1 : 1
            }
            if (!view.there && !view.windows.length) update()    // the fingers were back at the start for a moment
            view.hold(from + way * amount)
            const now = Date.now()
            past = past.concat([{ t: now, a: view.held }]).filter(p => now - p.t <= 60)
        } else if (pinched < -0.15 && !way) desk.act.apps()
        else if (way) {
            // Where they would coast to in 0.25 s decides, as between desktops (dynos/Spaces.hpp): a quarter of the way is enough, so
            // a short flick is too. Fingers that had stopped have no speed.
            const a = past[0], b = past[past.length - 1], speed = b && b.t > a.t && Date.now() - b.t < 50 ? (b.a - a.a) / (b.t - a.t) * 1000 : 0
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
        anchors.fill: parent
        look: panel.desk.look
        wallpaper: panel.desk.settings.wallpaper
        focus: true
        ground: GroundView {
            readonly property var lying: panel.desk.lying
            look: panel.desk.look
            wallpaper: panel.desk.settings.wallpaper
            area: panel.desk.ground.area
            ready: lying.ready
            files: panel.desk.ground.files
            kept: lying.places
            ordered: panel.desk.ground.ordered
            onOpened: some => { lying.open(some); view.close() }
            onWanted: (what, some) => lying.act(what, some)
            onCarried: now => lying.carry(now)
            onRenamed: (file, name) => lying.rename(file, name)
            onDropped: (urls, into) => lying.take(urls, into)
            onEmptied: view.close()
            onMenuWanted: (some, x, y) => { panel.desk.menus.screen = panel.screen; panel.desk.menus.show("ground", lying.menuOf(some), { x: x, y: y }) }
        }
        picture: ScreencopyView { property var handle: null; captureSource: handle; live: panel.visible }
        onFinished: Qt.callLater(panel.rest)
        onPicked: address => panel.compositor.raise(address)
        onDesktopPicked: id => panel.compositor.show(id)
        onDesktopWanted: { const last = Math.max(...desktops.map(d => d.id)); desktops = desktops.concat([{ id: last + 1, name: "Desktop " + (desktops.length + 1) }]) }
        onCarriedTo: (address, id) => { panel.compositor.move(address, id); windows = windows.map(w => w.address === address ? Object.assign({}, w, { desktop: id }) : w) }
        Keys.onEscapePressed: close()
    }
}
