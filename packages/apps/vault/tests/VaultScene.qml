import QtQuick
import "../shell/kit"
import "../shell/look"
import "../apps/vault"

// Vault with glass, which the tests of the window go without: light with a menu, and dark with the sheet of all keys over a list. The
// files are only words here, for a scene knows no C++.
Rectangle {
    id: scene
    implicitWidth: 1500
    implicitHeight: 640
    color: "#8fb4e8"
    property int phase: 0
    readonly property var names: ["Bridge/", "Letters/", "Music/", "Photos/", "Arch of the old bridge.pdf", "Budget.ods", "Crossing.mkv", "Loads.csv", "Notes on wind and weight.md", "Plans.zip", "Pressure line.svg", "Song of the river.flac", "Tower.jpg", "main.cpp"]
    readonly property var kinds: ({ pdf: ["pdf", "PDF document"], ods: ["table", "Spreadsheet"], mkv: ["video", "Matroska video"], csv: ["table", "CSV document"], md: ["text", "Markdown document"], zip: ["archive", "ZIP archive"], svg: ["image", "SVG image"], flac: ["sound", "FLAC audio"], jpg: ["image", "JPEG image"], cpp: ["code", "C++ source code"] })
    function entry(name, i) {
        const folder = name.endsWith("/"), kind = folder ? ["folder", "Folder"] : kinds[name.slice(name.lastIndexOf(".") + 1)]
        return { name: folder ? name.slice(0, -1) : name, path: "/home/ada/" + (folder ? name.slice(0, -1) : name), mime: "", group: kind[0], folder: folder, link: false, broken: false, hidden: false, writable: true, tags: i === 4 ? ["Red"] : [], dots: i === 4 ? ["#ff3b30"] : [], sizeText: folder ? "–" : 7 * i + " MB", dateText: "Today at 09:" + (10 + i), createdText: "Today at 08:00", kindText: kind[1], picture: "", depth: 0, open: false }
    }
    component Shelf: QtObject {
        property string location: ""
        property string title: "ada"
        property string folder: "/home/ada"
        property int count: scene.names.length
        property var sections: []
        property bool busy: false
        property string error: ""
        property string sort: "name"
        property bool backwards: false
        property string grouping: ""
        property bool foldersFirst: true
        property bool hidden: false
        property int current: -1
        property int picks: current < 0 ? 0 : 1
        signal changed()
        signal appeared(int index)
        function get(i) { return i >= 0 && i < count ? scene.entry(scene.names[i], i) : {} }
        function isPicked(i) { return i === current }
        function pick(i) { current = i }
        function pickNone() { current = -1 }
        function indexOf(path) { return scene.names.findIndex((n, i) => get(i).path === path) }
        function paths() { return current < 0 ? [] : [get(current).path] }
        function chosen() { return current < 0 ? [] : [get(current)] }
        function summary() { return current < 0 ? count + " items, 212 GB available" : "1 of " + count + " selected" }
        function reload() {}
        function holdPicks() {}
    }
    component Files: QtObject {
        id: files
        readonly property string home: "/home/ada"
        readonly property bool canPaste: false
        readonly property var cut: []
        property Component shelf: Component { Shelf {} }
        property Component facts: Component { QtObject { property var entry: ({}); property string path: ""; property string view: "none"; property string text: ""; property bool coloured: false; property string picture: ""; property var facts: []; property var inside: []; property string sizeText: ""; property int pages: 0; property real ratio: 0; property var sums: ({}); function open() {} function close() {} } }
        readonly property var jobs: QtObject { property bool busy: false; property var jobs: []; property string undoText: ""; property string redoText: ""; property real fraction: 0; signal asking(var job); signal troubled(var troubles); signal finished(var made, string into, string verb); signal changed() }
        readonly property var places: QtObject {
            signal opened(string path)
            signal wantsPassword(string uri)
            readonly property var sections: [
                { id: "favourites", title: "Favourites", rows: [["Recents", "clock"], ["Home", "house"], ["Desktop", "monitor"], ["Documents", "file-text"], ["Downloads", "download"]].map(r => ({ id: r[0], name: r[0], glyph: r[1], location: r[0] === "Home" ? files.home : r[0], tint: "", ejects: false })) },
                { id: "places", title: "Locations", rows: [["Computer", "hard-drive", false], ["HOLIDAY", "usb", true], ["Trash", "trash-2", false]].map(r => ({ id: r[0], name: r[0], glyph: r[1], location: r[0], tint: "", ejects: r[2] })) },
                { id: "tags", title: "Tags", rows: files.colours().map(c => ({ id: c.name, name: c.name, glyph: "circle", location: c.name, tint: c.colour, ejects: false })) }]
        }
        signal problem(string what)
        function listing() { return shelf.createObject(files) }
        function details() { return facts.createObject(files) }
        function colours() { return [{ name: "Red", colour: "#ff3b30" }, { name: "Green", colour: "#34c759" }, { name: "Blue", colour: "#0a84ff" }] }
        function groups() { return [] }
        function formats() { return ["zip", "7z"] }
        function templates() { return [] }
        function hasTerminal() { return true }
        function hasAirDrop() { return true }
        function canPrint() { return true }
        function isArchive() { return false }
        function targets() { return [{ kind: "document", title: "Document", formats: [{ id: "png", name: "PNG" }] }] }
        function apps() { return [{ id: "a", name: "Papers", standard: true }] }
        function way() { return [{ name: "Computer", path: "/" }, { name: "home", path: "/home" }, { name: "ada", path: "/home/ada" }] }
        function query() { return {} }
        function entry() { return {} }
    }
    component Desk: AppFrame {
        id: frame
        property bool dark: false
        property alias space: space
        look: Look { dark: frame.dark }
        title: "ada"
        sideShown: true
        leading: Leading { look: frame.barLook; space: space }
        tools: Tools { id: tools; look: frame.barLook; space: space }
        sidebar: Sidebar { id: places; anchors.fill: parent; look: frame.look; space: space }
        Space { id: space; anchors.fill: parent; look: frame.look; vault: Files {} store: QtObject { function remembered(name, otherwise) { return otherwise } function remember() {} } frame: frame; bar: tools; sidebarItem: places }
    }
    Desk { id: day; x: 20; y: 20; width: 720; height: 600 }
    Desk { id: night; x: 760; y: 20; width: 720; height: 600; dark: true }
    function at(t) {
        if (phase < 1) { phase = 1; night.space.run("view:list"); day.space.pane.list.pick(4); night.space.pane.list.pick(8) }
        if (t > 0.6 && phase < 2) { phase = 2; const p = day.space.mapToItem(null, 330, 200); day.space.popup(day.space.actions(), p.x, p.y, () => {}); night.space.showKeys() }
    }
}
