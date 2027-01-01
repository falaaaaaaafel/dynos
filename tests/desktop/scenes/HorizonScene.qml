import QtQuick
import "../shell/horizon"
import "../shell/look"
import "answers.js" as Answers

// Horizon on a wallpaper, with answers that the engine gave. 1 s: a word; 2 s: a unit; 3 s: a file with text; 4 s: emoji; 5 s: a command.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 800
    Image { id: desk; anchors.fill: parent; source: "../wallpapers/newton-prism-dark.jpg"; fillMode: Image.PreserveAspectCrop; sourceSize.width: 1600 }
    GlassGround { id: backdrop; of: desk }
    Look { id: look; dark: true; ground: backdrop }
    readonly property var names: ["Constants", "Epoch", "Firefox", "GIMP", "Inertia", "LibreOffice Writer", "LibreOffice Calc", "Lumen", "Photon", "Prism", "Quantum", "Resonance", "Sigma", "Steam", "Thunderbird", "Vault", "Waydroid", "Zoom", "Axiom", "Density", "Entropy", "Focal"]
    readonly property string shown: String(Qt.resolvedUrl("../wallpapers/newton-prism-dark.jpg")).slice(7) // the pictures in the answers are on no disk
    function icon(i) {
        const hex = "%23" + String(Qt.hsla(i * 0.137 % 1, 0.65, 0.55, 1)).slice(-6)
        return "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 100 100'><rect x='9' y='9' width='82' height='82' rx='20' fill='" + hex + "'/><circle cx='50' cy='50' r='20' fill='white' fill-opacity='.85'/></svg>"
    }
    HorizonView {
        id: view
        anchors.centerIn: parent
        look: look
        apps: scene.names.map((n, i) => ({ id: n, name: n, source: scene.icon(i), plate: false, kind: ["Office", "Graphics", "Network", "System"][i % 4] }))
        pictures: Object.assign({ "window:0x1": { source: scene.icon(2), plate: false } }, ...scene.names.map((n, i) => ({ ["app:" + n]: { source: scene.icon(i), plate: false } })))
        onAsked: (words, only) => { const a = Answers.SAID[words + "|" + only]; if (a) tell(words, only, a.answer, words || only ? a.hits.map(h => /\.png$/.test(h.path || "") ? Object.assign({}, h, { path: scene.shown }) : h) : ["Firefox", "Vault", "Quantum", "Sigma"].map(n => ({ id: "app:" + n, kind: "app", title: n }))) }
        onLooked: hit => peek = hit && /\.md$/.test(hit.path || "") ? "# Waves\n\nA wave carries energy, not matter.\n\n- amplitude\n- frequency\n" : ""
        Component.onCompleted: { open = true; opened() }
    }
    property int step: 0
    readonly property var steps: [[1, () => view.search.text = "fire"], [2, () => view.search.text = "12 km in miles"], [3, () => { view.search.text = "notes" }], [4, () => { view.search.text = ""; view.only = "sign" }],
        [5, () => { view.only = ""; view.search.text = "> df -h"; view.run = { q: "df -h", text: "Filesystem      Size  Used Avail Use% Mounted on\n/dev/disk       226G  112G  114G  50% /\n", done: true, code: 0 } }]]
    function at(t) { if (steps[step] && t > steps[step][0]) steps[step++][1]() }
}
