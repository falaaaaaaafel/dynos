import QtQuick
import "../shell/look"
import "../shell/bar"
import "../shell/bar/Menus.js" as Menus
import "../shell/kit"
import "../shell/mission"

// Mission Control: 0.2 s fingers pull it half open, 0.5 s they let go. 1.4 s ⌘Tab over it. Left at the top the menu bar.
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
        .map((w, i) => ({ address: "0x" + i, title: w[0], x: w[1], y: w[2], w: w[3], h: w[4], source: icon(w[5]), plate: false, handle: w[5], desktop: i === 5 ? 2 : 1 }))

    MissionView {
        id: mission
        anchors.fill: parent
        look: theme
        windows: scene.windows
        desktops: [{ id: 1, name: "Desktop 1" }, { id: 2, name: "Desktop 2" }, { id: 3, name: "Desktop 3" }]
        wallpaper: Qt.resolvedUrl("../wallpapers/newton-prism-" + (scene.dark ? "dark" : "light") + ".jpg")
        picture: Rectangle {
            property var handle: 0
            radius: 12
            color: scene.dark ? "#242426" : "#ffffff"
            clip: true
            Rectangle { width: parent.width * 0.24; height: parent.height; color: Qt.hsla(parent.handle, 0.4, scene.dark ? 0.24 : 0.9, 1); radius: 12 }
        }
    }
    readonly property var act: ({ press: () => {}, recents: () => [], place: () => {} })
    BarView {
        id: bar
        width: parent.width
        look: theme
        bright: !scene.dark
        menus: Menus.of({ id: "firefox", name: "Firefox", windows: scene.windows, active: "0x1", minimized: ["0x3"], full: false }, scene.act)
        status: [{ id: "battery", text: "82%", level: 0.82, charging: true }, { id: "network", glyph: "wifi" }, { id: "centre", glyph: "sliders-horizontal" }, { id: "clock", text: "Wed 30 Dec  16:34" }]
    }
    MenuSheet { id: menu; look: over; x: bar.placeOf(bar.open).x; y: 31; width: implicitWidth; height: implicitHeight; items: bar.open > 0 ? bar.menus[bar.open - 1].items : []; open: bar.open > 0 }
    SwitcherView { id: tab; visible: false; look: over; anchors.centerIn: parent; apps: ["Firefox", "Vault", "Quantum", "Sigma", "Writer"].map((n, i) => ({ id: n, name: n, source: scene.icon(i / 6), plate: i === 4 })) }

    function at(t) {
        if (t < 0.5) mission.hold(Math.max(0, (t - 0.2) * 1.6))
        else if (phase < 1) { phase = 1; mission.open(1.6) }
        if (t > 1.4 && phase < 2) { phase = 2; tab.visible = true; tab.step(1); tab.step(1) }
        if (t > 2 && phase < 3) { phase = 3; tab.visible = false; mission.close(); bar.open = 5 }
    }
}
