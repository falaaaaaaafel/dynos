import QtQuick
import "../shell/launcher"
import "../shell/look"

// The window with all apps on a wallpaper. 1.2 s: a word is typed.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 800
    Image { id: desk; anchors.fill: parent; source: "../wallpapers/newton-prism-dark.jpg"; fillMode: Image.PreserveAspectCrop; sourceSize.width: 1600 }
    GlassGround { id: backdrop; of: desk }
    Look { id: look; dark: true; ground: backdrop }
    readonly property var names: ["Constants", "Epoch", "Firefox", "GIMP", "Inertia", "LibreOffice Writer", "LibreOffice Calc", "Lumen", "Photon", "Prism", "Quantum", "Resonance", "Sigma", "Steam", "Thunderbird", "Vault", "Waydroid", "Zoom", "Axiom", "Density", "Entropy", "Focal"]
    function icon(i) {
        const hex = "%23" + String(Qt.hsla(i * 0.137 % 1, 0.65, 0.55, 1)).slice(-6)
        return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect x='9' y='9' width='82' height='82' rx='20' fill='" + hex + "'/><circle cx='50' cy='50' r='20' fill='white' fill-opacity='.85'/></svg>"
    }
    AppsView {
        id: view
        anchors.centerIn: parent
        look: look
        open: true
        apps: scene.names.map((n, i) => ({ id: n, name: n, source: scene.icon(i), plate: false, about: n === "Sigma" ? "Calculator" : "", kind: ["Office", "Graphics", "Network", "System"][i % 4] }))
        Component.onCompleted: opened()
    }
    function at(t) { if (t > 1.2 && view.search.text === "") view.search.text = "calc" }
}
