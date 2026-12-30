pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Networking
import Quickshell.Services.SystemTray
import Quickshell.Services.UPower
import Quickshell.Wayland
import "../bar"
import "../bar/Menus.js" as Menus

// The menu bar of one screen. DynoShell keeps the room for it free and has its island in the middle.
PanelWindow {
    id: panel
    required property var desk            // shell.qml
    readonly property var compositor: desk.compositor
    readonly property var apps: desk.apps
    readonly property string owner: "bar " + screen.name

    anchors { top: true; left: true; right: true }
    implicitHeight: 30
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-bar"
    WlrLayershell.layer: WlrLayer.Top

    readonly property var handed: compositor.window ? desk.appMenus.titlesOf(compositor.active) : null
    readonly property var menus: Menus.join(Menus.of({
        id: apps.active, name: apps.nameOf(apps.active), windows: apps.windowsOf(apps.active), active: compositor.window ? compositor.active : "",
        minimized: compositor.minimized, full: !!compositor.window && compositor.window.fullscreen > 0 }, desk.act), handed)
    function open(which) {
        if (which < 0 || which > menus.length) return
        const menu = which > 0 ? menus[which - 1] : null
        view.open = which
        if (menu && menu.entry) return desk.appMenus.items(menu.entry, menu, items => { if (view.open === which) panel.hang(which, items) })
        hang(which, which === 0 ? Menus.system(desk.act) : menu.items)
    }
    function hang(which, items) {
        const p = view.placeOf(which)
        desk.menus.screen = screen
        desk.menus.show(owner, items, { x: p.x, y: p.y + 2 })
    }

    BarView {
        id: view
        anchors.fill: parent
        look: panel.desk.look
        bright: panel.desk.bright
        menus: panel.menus
        status: panel.status
        onWanted: which => panel.open(which)
        onChosen: (id, button) => {
            const place = { battery: "power", network: "control-centre", centre: "control-centre", clock: "notifications" }[id]
            if (place) return panel.desk.island(place)
            const item = SystemTray.items.values.find(i => i.id === id)
            if (item && (button === Qt.RightButton || item.onlyMenu)) item.display(panel, panel.width - 260, panel.height)
            else if (item) item.activate()
        }
    }
    Connections {
        target: panel.desk.menus
        enabled: panel.desk.menus.owner === panel.owner || view.open >= 0
        function onOver(x, y) { const at = view.at(x, y); if (at >= 0 && at !== view.open) panel.open(at) }
        function onBeside(way) { Qt.callLater(() => panel.open((view.last + way + panel.menus.length + 1) % (panel.menus.length + 1))) }
        function onClosed() { view.last = view.open; view.open = -1 }
    }

    readonly property var battery: UPower.displayDevice
    readonly property var linked: Networking.devices.values.find(d => d.connected) || null
    readonly property var status: SystemTray.items.values.filter(i => i.status !== Status.Passive).map(i => ({ id: i.id, picture: i.icon })).concat(
        battery && battery.isLaptopBattery ? [{ id: "battery", text: Math.round(battery.percentage * 100) + "%", level: battery.percentage, charging: battery.state === UPowerDeviceState.Charging || battery.state === UPowerDeviceState.FullyCharged }] : [],
        [{ id: "network", glyph: !linked ? "wifi-off" : linked.type === DeviceType.Wired ? "network" : "wifi" }, { id: "centre", glyph: "sliders-horizontal" },
         { id: "clock", text: Qt.formatDateTime(clock.date, "ddd d MMM  HH:mm") }])
    SystemClock { id: clock; precision: SystemClock.Minutes }
}
