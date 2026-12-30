pragma ComponentBehavior: Bound
import QtQuick

// What stands on every page: its number, and words across it.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    property var p: folio.prints
    function put(some) { p = Object.assign({}, p, some) }
    wide: 480
    title: "Page Numbers and Watermark"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Apply", accent: true }]
    onCancelled: open = false
    onPressed: id => { if (id) folio.setPrints(Object.assign({}, p, { water: water.text.trim(), first: parseInt(first.text) || 1, skip: Math.max(0, parseInt(skip.text) || 0) })); open = false }
    Column {
        width: parent.width
        spacing: 10
        Check { width: parent.width; look: sheet.look; text: "Page Numbers"; on: sheet.p.numbers; onToggled: on => sheet.put({ numbers: on }) }
        Column {
            visible: sheet.p.numbers
            width: parent.width
            spacing: 10
            Pair { look: sheet.look; label: "Format"; Segments { width: parent.width; look: sheet.look; items: [{ id: "%1", label: "3" }, { id: "%1 / %2", label: "3 / 12" }, { id: "Page %1 of %2", label: "Page 3 of 12" }]; chosen: sheet.p.form; onPicked: id => sheet.put({ form: id }) } }
            Pair { look: sheet.look; label: "Position"; Choice { look: sheet.inner; space: sheet.space; hint: "Position"; items: [{ id: "bottom", label: "Bottom Center" }, { id: "bottom-left", label: "Bottom Left" }, { id: "bottom-right", label: "Bottom Right" }, { id: "bottom-outer", label: "Bottom Outside" }, { id: "top", label: "Top Center" }, { id: "top-left", label: "Top Left" }, { id: "top-right", label: "Top Right" }, { id: "top-outer", label: "Top Outside" }]; chosen: sheet.p.place; onPicked: id => sheet.put({ place: id }) } }
            Pair { look: sheet.look; label: "Font Size"; Segments { width: parent.width; look: sheet.look; items: ["8", "9", "10", "11", "12", "14"].map(s => ({ id: s, label: s })); chosen: String(sheet.p.size); onPicked: id => sheet.put({ size: Number(id) }) } }
            Field { id: first; width: parent.width; look: sheet.look; label: "Start At"; lead: 110; text: String(sheet.p.first) }
            Field { id: skip; width: parent.width; look: sheet.look; label: "Skip First"; lead: 110; text: String(sheet.p.skip) }
        }
        Field { id: water; width: parent.width; look: sheet.look; label: "Watermark"; lead: 110; text: sheet.p.water; onSubmitted: sheet.submit() }
        Pair { look: sheet.look; label: "Opacity"; visible: water.text !== ""; Slide { width: parent.width; look: sheet.look; name: "Opacity"; from: 0.05; to: 1; value: sheet.p.strength; onMoved: v => sheet.put({ strength: v }) } }
        Pair { look: sheet.look; label: "Angle"; visible: water.text !== ""; Segments { width: parent.width; look: sheet.look; items: [{ id: "-45", label: "Diagonal Up" }, { id: "0", label: "Horizontal" }, { id: "45", label: "Diagonal Down" }]; chosen: String(sheet.p.turn); onPicked: id => sheet.put({ turn: Number(id) }) } }
        Text { width: parent.width; wrapMode: Text.Wrap; text: "Page numbers and watermarks become part of the page when you save."; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
