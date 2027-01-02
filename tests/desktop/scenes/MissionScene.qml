import QtQuick
import "../shell/look"
import "../shell/menus/Menus.js" as Menus
import "../shell/kit"
import "../shell/mission"

// Mission Control: 0.2 s fingers pull it half open, 0.5 s they let go. 1.4 s ⌘Tab over it, 2 s a menu.
Item {
    id: scene
    implicitWidth: 1440
    implicitHeight: 900
    property bool dark: false
    property int phase: 0
    Look { id: theme; dark: scene.dark }
    Look { id: over; dark: scene.dark; ground: backdrop }
    GlassGround { id: backdrop; of: mission }

    function icon(hue) {
        const hex = "%23" + String(Qt.hsla(hue, 0.7, 0.55, 1)).slice(-6)
        return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect x='9' y='9' width='82' height='82' rx='20' fill='" + hex + "'/><circle cx='50' cy='50' r='20' fill='white' fill-opacity='.85'/></svg>"
    }
    readonly property var windows: [["Vault", 80, 90, 860, 540, 0.58], ["Firefox — dynOS", 420, 60, 960, 700, 0.05], ["Quantum", 700, 420, 640, 400, 0.75], ["Sigma", 120, 480, 300, 360, 0.1], ["Report.odt", 200, 140, 720, 640, 0.6], ["Mail", 40, 40, 900, 600, 0.55]]
        .map((w, i) => ({ address: "0x" + i, title: w[0], x: w[1], y: w[2], w: w[3], h: w[4], source: icon(w[5]), plate: false, handle: w[5], desktop: i === 5 ? 2 : 1,
            active: i === 0, full: false, edge: i % 3 === 2 ? { side: 10, top: 52, bar: 52 } : i % 3 ? { side: 10, top: 10, bar: 0 } : { side: 0, top: 0, bar: 0 } }))

    MissionView {
        id: mission
        anchors.fill: parent
        look: theme
        onCoveringChanged: if (covering) laid()
        windows: scene.windows
        desktops: [{ id: 1, name: "Desktop 1" }, { id: 2, name: "Desktop 2" }, { id: 3, name: "Desktop 3" }]
        wallpaper: Qt.resolvedUrl("../wallpapers/newton-prism-" + (scene.dark ? "dark" : "light") + ".jpg")
        picture: Rectangle {
            property var handle: 0
            color: scene.dark ? "#1e1e20" : "#ffffff"
            Rectangle { width: parent.width * 0.24; height: parent.height; color: Qt.hsla(parent.handle, 0.4, scene.dark ? 0.24 : 0.9, 1) }
        }
    }
    readonly property var act: ({ press: () => {}, recents: () => [], place: () => {} })
    MenuSheet {
        id: menu
        look: over
        x: 420; y: 31
        width: implicitWidth; height: implicitHeight
        items: Menus.of({ id: "firefox", name: "Firefox", windows: scene.windows, active: "0x1", minimized: ["0x3"], full: false }, scene.act)[4].items
    }
    SwitcherView { id: tab; look: over; anchors.centerIn: parent; apps: ["Firefox", "Vault", "Quantum", "Sigma", "Writer"].map((n, i) => ({ id: n, name: n, source: scene.icon(i / 6), plate: i === 4 })) }

    function at(t) {
        if (t < 0.5) mission.hold(Math.max(0, (t - 0.2) * 1.6))
        else if (phase < 1) { phase = 1; mission.open(1.6) }
        if (t > 1.4 && phase < 2) { phase = 2; tab.open = true; tab.step(1); tab.step(1) }
        if (t > 2 && phase < 3) { phase = 3; tab.open = false; mission.close(); menu.open = true }
    }
}
