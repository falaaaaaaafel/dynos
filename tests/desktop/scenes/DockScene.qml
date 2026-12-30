import QtQuick
import "../shell/dock"
import "../shell/look"

// A Dock with coloured squares for apps, on a wallpaper-like gradient.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 420
    property bool dark: false
    property real phase: 0
    Rectangle {
        id: desk
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0; color: scene.dark ? "#101a33" : "#a9c8f2" }
            GradientStop { position: 1; color: scene.dark ? "#3a2748" : "#f3cfc2" }
        }
    }
    GlassGround { id: backdrop; of: desk }
    Look { id: look; dark: scene.dark; ground: backdrop }

    readonly property var names: ["Files", "Firefox", "Mail", "Calendar", "Terminal", "Code", "Photos", "Music", "Settings"]
    readonly property var hues: [0.58, 0.05, 0.6, 0.0, 0.0, 0.6, 0.9, 0.97, 0.0]
    function icon(i) {
        const c = Qt.hsla(hues[i % 9], i === 4 || i === 8 ? 0 : 0.75, i === 4 ? 0.2 : 0.55, 1), hex = "%23" + String(c).slice(-6)
        return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect x='9' y='9' width='82' height='82' rx='20' fill='" + hex + "'/><circle cx='50' cy='50' r='20' fill='white' fill-opacity='.85'/></svg>"
    }
    property var list: names.map((n, i) => ({ id: n, kind: "app", name: n, source: icon(i), plate: false, running: i % 3 === 0, badge: i === 2 ? "12" : "", progress: i === 6 ? 0.6 : -1, starting: false }))
        .concat([{ id: "line", kind: "line" }, { id: "downloads", kind: "stack", name: "Downloads", source: icon(5), plate: false, progress: -1 }, { id: "trash", kind: "trash", name: "Trash", source: icon(8), plate: true, progress: -1 }])

    DockView {
        id: dock
        anchors.fill: parent
        look: look
        items: scene.list
    }

    // 1 s: the pointer goes over the Dock. 2 s: it leaves. 2.2 s: an app starts and a window lands. 3.6 s: a push.
    function at(t) {
        if (t < 1) dock.pointer = -1
        else if (t < 2) dock.pointer = 480 + (t - 1) * 260
        else dock.pointer = -1
        if (t > 2.2 && phase < 1) {
            phase = 1
            dock.jump("Calendar")
            dock.land("downloads", 3)
        }
        if (t > 3.6 && phase < 2) {
            phase = 2
            dock.push(0, 800)
        }
    }
}
