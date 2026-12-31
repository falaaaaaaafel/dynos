import QtQuick
import "../shell/dock/Stack.js" as Stack
import "../shell/ground"
import "../shell/ground/Ground.js" as Ground
import "../shell/look"

// The files on the desktop: some of them, three chosen, one with a new name, all of it on a dark wallpaper too.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 800
    property bool dark: false
    property int phase: 0
    property var kept: ({})
    readonly property string paper: "../wallpapers/" + (dark ? "newton-prism-dark.jpg" : "newton-prism-light.jpg")
    Image { id: desk; anchors.fill: parent; source: scene.paper; fillMode: Image.PreserveAspectCrop }
    Look { id: theme; dark: scene.dark }

    property var names: ["Contract Draft.docx", "Budget 2027.xlsx", "Invoice 0412.pdf", "Holiday", "Interview.mp3", "Trailer final cut.mp4", "Brand Assets.zip", "Launch Plan.pptx", "Projects",
        "A very long name of a file that nobody would ever want to read in full.txt", "notes.md", "Poster.psd"]
    GroundView {
        id: view
        anchors.fill: parent
        look: theme
        wallpaper: Qt.resolvedUrl(scene.paper)
        area: Qt.rect(12, 64, 1256, 640)
        ready: true
        files: Stack.sorted(scene.names.map((n, i) => Stack.fileOf(n, "file:///d/" + encodeURIComponent(n), "/d/" + n, !n.includes("."), 1000 - i)), "name")
        kept: scene.kept
        onPlaced: now => scene.kept = now
        onCarried: now => scene.kept = now
        onRenamed: (file, name) => { scene.kept = Object.assign({}, scene.kept, { [name]: scene.kept[file.name] }); scene.names = scene.names.map(n => n === file.name ? name : n) }
    }
    property real since: 0
    function step(t, after) { if (t - since < after) return false; since = t; ++phase; return true }
    function at(t) {
        if (phase === 0) { if (step(t, 0.6)) { view.chosen = ["Holiday", "Projects", "Invoice 0412.pdf"]; view.carriedFrom = Qt.point(1200, 100); view.carrying = true; view.drop(700, 260, []); view.carrying = false } }
        else if (phase === 1) { if (step(t, 1.2)) view.rename("Budget 2027.xlsx") }
        else if (phase === 2) { if (step(t, 0.6)) { view.naming = ""; scene.dark = true; view.chosen = ["Holiday"] } }
        else if (phase === 3) { if (step(t, 0.8)) scene.names = scene.names.concat(["New File.png"]) }
    }
}
