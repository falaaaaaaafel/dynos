import QtQuick
import "../shell/dock/Stack.js" as Stack
import "../shell/ground"
import "../shell/ground/Ground.js" as Ground
import "../shell/kit"
import "../shell/look"

// The desktop in stacks: closed, the pictures opened, another pile turned through, and the menu of one on a dark wallpaper.
Item {
    id: scene
    implicitWidth: 1512
    implicitHeight: 945
    property bool dark: false
    property int phase: 0
    property var kept: ({})
    readonly property string paper: "../wallpapers/" + (dark ? "newton-prism-dark.jpg" : "newton-prism-light.jpg")
    Image { id: desk; anchors.fill: parent; source: scene.paper; fillMode: Image.PreserveAspectCrop }
    GlassGround { id: backdrop; of: desk }
    Look { id: theme; dark: scene.dark }
    Look { id: glass; dark: scene.dark; ground: backdrop }

    readonly property var pictures: ({ "Beach at noon.jpg": "folds-sand", "Rain.jpg": "glass-rain", "Forest walk.jpg": "hills-forest", "Harbour.jpg": "mist-sea", "Moon over the hills.jpg": "hills-moon", "Peach sky.png": "mist-peach", "Roof tiles.jpg": "tiles-day",
        "Wind.jpg": "lines-wind", "Night folds.jpg": "folds-night", "Morning.jpg": "folds-morning", "Dusk.jpg": "hills-dusk", "Screenshot 2026-12-30 at 09.12.png": "tiles-night", "Screenshot 2026-12-31 at 11.40.png": "newton-orbits-light", "screenshot-20261231-134010.png": "newton-rings-dark" })
    readonly property var others: ["Contract Draft.docx", "Budget 2027.xlsx", "Invoice 0412.pdf", "Invoice 0413.pdf", "Offer.pdf", "Holiday", "Interview.mp3", "Trailer final cut.mp4", "Drone.mov", "Brand Assets.zip", "Launch Plan.pptx", "Projects", "notes.md", "Letter to the landlord.odt", "Plan.txt", "data.csv"]
    property var names: Object.keys(pictures).concat(others)
    function fileOf(name, i) {
        const f = Stack.fileOf(name, "file:///d/" + encodeURIComponent(name), "/d/" + name, !name.includes("."), 1000 - i)
        if (pictures[name]) f.picture = String(Qt.resolvedUrl("../wallpapers/" + pictures[name] + ".jpg"))
        return f
    }
    GroundView {
        id: view
        anchors.fill: parent
        look: theme
        wallpaper: Qt.resolvedUrl(scene.paper)
        area: Qt.rect(12, 64, 1488, 765)
        ready: true
        stacks: "kind"
        files: Stack.sorted(scene.names.map(scene.fileOf), "name")
        kept: scene.kept
        onPinned: now => scene.kept = Object.assign({}, scene.kept, now)
    }
    MenuSheet {
        id: menu
        look: glass
        width: implicitWidth
        height: implicitHeight
        items: [{ label: "Open All" }, { label: "Open With", items: [{ label: "Prism" }] }, { label: "Show in Vault" }, { line: true }, { label: "New Folder with These" }, { label: "Compress" }, { label: "Move To", items: [{ label: "Pictures" }] }, { line: true }, { label: "Copy 11 Items", key: "⌘C" }, { label: "Share with AirDrop…" }, { line: true }, { label: "Keep in This Place", checked: false }, { line: true }, { label: "Move to Trash", key: "⌘⌫" }]
    }
    // Each step waits until all of the one before has been seen, however busy the computer is.
    property int frames: 0
    function step() { if (++frames < 60) return false; frames = 0; ++phase; return true }
    function at(t) {
        const images = view.heaps["//kind image"], papers = view.heaps["//kind pdf"]
        if (phase === 0) { if (step()) view.toggle("//kind image") }
        else if (phase === 1) { if (step()) { view.toggle("//kind image"); papers.turnBy(1, false) } }
        else if (phase === 2) { if (step()) { scene.dark = true; papers.rest(); view.chosen = ["//kind image"]; menu.x = images.x - menu.width + 40; menu.y = images.y + 40; menu.open = true } }
        else if (phase === 3) { if (step()) { menu.open = false; view.chosen = []; view.toggle("//kind image"); view.toggle("//kind document") } }
        else ++frames
    }
}
