import QtQuick
import Quickshell
import Quickshell.Wayland
import "../ground"
import "../physics"
import "Under.js" as Under

// The desktop between the wallpaper and the windows. A click on it gives it the keyboard, a pointer on its way does not
// (packages/hyprland, processMouseDownNormal).
PanelWindow {
    id: panel
    required property var desk
    readonly property var lying: desk.lying
    readonly property alias view: view
    // What the island and the Dock keep for themselves: left, top, right, bottom.
    readonly property var taken: desk.compositor.monitor && desk.compositor.monitor.lastIpcObject && desk.compositor.monitor.lastIpcObject.reserved || [0, 52, 0, 90]

    function menuAt(x, y) { return Under.open(view, x, y) } // on the screen

    screen: desk.screen
    anchors { top: true; bottom: true; left: true; right: true }
    color: "transparent"
    Pulse {}
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-ground"
    WlrLayershell.layer: WlrLayer.Bottom
    WlrLayershell.keyboardFocus: WlrKeyboardFocus.OnDemand

    GroundView {
        id: view
        anchors.fill: parent
        opacity: 1 - panel.desk.mission.behind
        look: panel.desk.look
        wallpaper: panel.desk.settings.wallpaper
        area: Qt.rect(panel.taken[0] + 12, panel.taken[1] + 12, panel.width - panel.taken[0] - panel.taken[2] - 24, panel.height - panel.taken[1] - panel.taken[3] - 20)
        ready: panel.lying.ready
        files: panel.desk.settings.kept.desktopFiles ? panel.lying.files : []
        kept: panel.lying.places
        ordered: panel.desk.settings.kept.desktopSort !== ""
        stacks: panel.lying.stacks
        today: panel.lying.today
        focus: true
        onGridChanged: panel.lying.grid = grid
        onOpened: some => { panel.lying.open(some); panel.desk.mission.leave("desktop") }
        onEmptied: panel.desk.mission.leave("desktop")
        onWanted: (what, some) => panel.lying.act(what, some)
        onPlaced: now => panel.lying.place(now)
        onCarried: now => panel.lying.carry(now)
        onPinned: now => panel.lying.pin(now)
        onRenamed: (file, name) => panel.lying.rename(file, name)
        onDropped: (urls, into) => panel.lying.take(urls, into)
        onMenuWanted: (some, x, y, pile) => panel.lying.withMenu(some, () => { panel.desk.menus.screen = panel.screen; panel.desk.menus.show("ground", pile ? panel.lying.menuOfPile(some, pile) : panel.lying.menuOf(some), { x: x, y: y }) }, pile)
    }
    Connections { target: panel.lying; function onNaming(name) { view.rename(name) } }
}
