import QtQuick
import "../shell/dock"
import "../shell/dock/Stack.js" as Stack
import "../shell/look"

// The Downloads of the Dock: as a fan, as a grid with more files, and as a list in the dark.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 800
    property bool dark: false
    property int phase: 0
    Image { id: desk; anchors.fill: parent; source: "../wallpapers/" + (scene.dark ? "newton-prism-dark.jpg" : "newton-prism-light.jpg"); fillMode: Image.PreserveAspectCrop }
    GlassGround { id: backdrop; of: desk }
    Look { id: theme; dark: scene.dark; ground: backdrop }
    Look { id: flat; dark: scene.dark; solid: true }

    readonly property var names: ["Contract Draft.docx", "Budget 2027.xlsx", "Invoice 0412.pdf", "Holiday", "Interview.mp3", "Trailer final cut.mp4", "Brand Assets.zip", "Launch Plan.pptx", "setup.exe",
        "A very long name of a file that nobody would ever want to read in full.txt", "Inter.ttf", "notes.md", "archlinux.iso", "script.py", "Movie.dmg", "Poster.psd", "letter.odt", "data.csv", "Podcast.flac", "backup.tar", "Invoice 0413.pdf", "Invoice 0414.pdf", "book.epub", "Photo.raw"]
    function made(count) { return Stack.sorted(names.slice(0, count).map((n, i) => Stack.fileOf(n, "file:///d/" + encodeURIComponent(n), "/d/" + n, !n.includes("."), 1000 - i)), "added") }
    readonly property var icons: ["", "", "", "", "", "", "", "", ""]
    DockView { id: dock; anchors.fill: parent; look: theme; items: ["a", "b", "c", "d", "e", "f"].map(i => ({ id: i, kind: "app", name: i, source: "", plate: true, progress: -1, badge: "" })).concat([{ id: "line", kind: "line" }, { id: "downloads", kind: "stack", name: "Downloads", source: "", plate: true, progress: -1, badge: "" }, { id: "trash", kind: "trash", name: "Trash", source: "", plate: true, progress: -1, badge: "" }]) }
    StackView { id: view; anchors.fill: parent; look: theme; plain: flat; title: "Downloads"; files: scene.made(7) }
    function show() { const t = dock.tileOf("downloads"); view.from = Qt.rect(t.x, t.y, t.width, t.height); view.open = true }
    // Each step waits for the one before, so a busy computer shows the same pictures, only later.
    property real since: 0
    function step(t, after) { if (t - since < after) return false; since = t; ++phase; return true }
    function at(t) {
        if (phase === 0) { const tile = dock.tileOf("downloads"); if (tile && dock.settled && tile.y > 400 && step(t, 0.3)) show() }
        else if (phase === 1) { if (step(t, 1)) view.at = 3 }
        else if (phase === 2) { if (step(t, 0.7)) view.open = false }
        else if (phase === 3) { if (step(t, 0.4)) { view.files = made(24); show() } }
        else if (phase === 4) { if (step(t, 0.8)) view.at = 6 }
        else if (phase === 5) { if (step(t, 0.8)) { view.open = false; scene.dark = true; view.wanted = "list" } }
        else if (phase === 6) { if (step(t, 0.4)) { show(); view.at = 2 } }
    }
}
