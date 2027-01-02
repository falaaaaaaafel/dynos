pragma ComponentBehavior: Bound
import QtQuick

// Another file from this one: in which format, how good, how large. The size below is that of the real file: it is made to find out.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    readonly property bool pdf: space.pdf
    property string format: pdf ? "pdf" : suited()
    property bool squeeze: false
    property var leaves: []
    property string which: leaves.length ? "some" : pdf ? "all" : "one"
    property real quality: 85
    property string size: "0"             // the longest side of a picture; 0: as it is
    property string dpi: "150"
    property bool flat: false
    property bool clean: false
    property bool locks: false
    readonly property var kind: space.prism.formats.find(f => f.id === format) || ({ id: "pdf", name: "PDF", ending: "pdf", quality: false })
    readonly property var some: leaves.length ? leaves : space.picks
    readonly property int count: which === "all" ? folio.count : which === "some" ? some.length : 1
    readonly property var how: Object.assign({ format: format, leaves: which === "all" ? [] : which === "some" ? some : [folio.currentLeaf], quality: Math.round(quality), clean: clean }, format === "pdf" ? { flat: flat, squeeze: squeeze, dpi: Number(dpi) } : pdf ? { dpi: Number(dpi) } : Number(size) ? { longest: Number(size) } : {}, format === "pdf" && locks && word.text ? { password: word.text } : {})
    property string tells: ""
    property bool looking: true
    function suited() { const m = /\.([a-z0-9]+)$/i.exec(folio.title), e = m ? m[1].toLowerCase() : "", f = space.prism.formats.find(x => x.ending === e || x.id === e); return f ? f.id : "png" }
    function bytes(b) { return b < 1000 ? b + " bytes" : b < 1e6 ? (b / 1e3).toFixed(0) + " kB" : (b / 1e6).toFixed(b < 1e7 ? 2 : 1) + " MB" }
    readonly property string wish: JSON.stringify(how) // an object made anew is no other wish
    onWishChanged: { looking = true; soon.restart() }
    Timer { id: soon; interval: 260; running: true; onTriggered: if (sheet.open) sheet.folio.estimate(sheet.how) }
    Connections {
        target: sheet.folio
        function onEstimated(b, s, trouble) { sheet.looking = false; sheet.tells = trouble || (sheet.count > 1 && sheet.format !== "pdf" ? "First image: " : "") + sheet.bytes(b) + (sheet.old > 0 && sheet.format === "pdf" && sheet.which === "all" ? (sheet.squeeze && b >= sheet.old ? ", not smaller than the current " + sheet.bytes(sheet.old) : ", currently " + sheet.bytes(sheet.old)) : "") + (s.width > 0 ? ", " + s.width + " × " + s.height + " pixels" : "") }
    }
    readonly property real old: folio.path ? space.prism.weight(folio.path) : 0
    wide: 480
    title: squeeze ? "Reduce File Size" : "Export"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Export…", accent: true, off: count < 1 || format === "pdf" && !squeeze && locks && word.text === "" }]
    onCancelled: open = false
    onPressed: id => {
        open = false
        if (!id) return
        const h = how, f = folio, many = count > 1 && format !== "pdf", start = space.prism.suggested(f, kind.ending)
        if (many) space.prism.chooser.folder("Export To", start.slice(0, start.lastIndexOf("/")), urls => f.exportTo(urls[0], h))
        else space.prism.chooser.save("Export", start, urls => f.exportTo(urls[0], h))
    }
    Column {
        width: parent.width
        spacing: 10
        Pair { look: sheet.look; label: sheet.pdf ? "Pages" : "Images"; visible: sheet.folio.count > 1; Segments { width: parent.width; look: sheet.look; items: [{ id: "one", label: "Current" }, { id: "some", label: sheet.some.length > 1 ? sheet.some.length + " Selected" : "Selected", off: sheet.some.length < 1 }, { id: "all", label: "All " + sheet.folio.count }]; chosen: sheet.which; onPicked: id => sheet.which = id } }
        Pair { look: sheet.look; label: "Format"; visible: !sheet.squeeze; Choice { look: sheet.inner; space: sheet.space; hint: "Format"; items: [{ id: "pdf", label: "PDF" }].concat(sheet.space.prism.formats.map(f => ({ id: f.id, label: f.name }))); chosen: sheet.format; onPicked: id => sheet.format = id } }
        Pair {
            look: sheet.look
            label: "Quality"
            visible: sheet.kind.quality || sheet.squeeze
            Item { width: parent.width; height: 24; Slide { anchors.verticalCenter: parent.verticalCenter; width: parent.width - 52; look: sheet.look; name: "Quality"; from: 10; to: 100; value: sheet.quality; onMoved: v => sheet.quality = v } Text { anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: Math.round(sheet.quality) + "%"; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12; features: ({ tnum: 1 }) } } }
        }
        Pair { look: sheet.look; label: "Resolution"; visible: sheet.pdf && sheet.format !== "pdf" || sheet.squeeze; Segments { width: parent.width; look: sheet.look; items: ["72", "100", "150", "200", "300", "600"].map(d => ({ id: d, label: d })); chosen: sheet.dpi; onPicked: id => sheet.dpi = id } }
        Pair { look: sheet.look; label: "Longest Side"; visible: !sheet.pdf && sheet.format !== "pdf"; Choice { look: sheet.inner; space: sheet.space; hint: "Longest Side"; items: [{ id: "0", label: "Original" }].concat(["4096", "3000", "2048", "1600", "1280", "1024", "640", "256"].map(s => ({ id: s, label: s + " pixels" }))); chosen: sheet.size; onPicked: id => sheet.size = id } }
        Check { visible: sheet.format === "pdf"; width: parent.width; look: sheet.look; text: "Flatten Annotations and Form Fields"; on: sheet.flat; onToggled: on => sheet.flat = on }
        Check { width: parent.width; look: sheet.look; text: sheet.pdf ? "Remove metadata (title, author, apps)" : "Remove metadata (camera, location, date)"; on: sheet.clean; onToggled: on => sheet.clean = on }
        Check { visible: sheet.format === "pdf" && !sheet.squeeze; width: parent.width; look: sheet.look; text: "Require Password to Open"; on: sheet.locks; onToggled: on => { sheet.locks = on; if (on) word.input.forceActiveFocus() } }
        Field { id: word; visible: sheet.locks && sheet.format === "pdf"; width: parent.width; look: sheet.look; label: "Password"; secret: true; onSubmitted: sheet.submit() }
        Text { width: parent.width; topPadding: 2; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: sheet.looking ? "Estimating size…" : sheet.tells; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
    }
}
