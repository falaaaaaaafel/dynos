pragma ComponentBehavior: Bound
import QtQuick

// How many pixels, and how large they are on paper. One of the three lengths follows from the other two: pixels = inches × dpi.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    readonly property var l: folio.leafFacts(folio.currentLeaf)
    readonly property bool many: space.picks.length > 1
    property real w: l.wide
    property real h: l.high
    property real dpi: l.dpi > 0 ? Math.round(l.dpi) : 72
    property bool even: true
    property bool redo: true              // the pixels are made anew; else only their size on paper changes
    property string unit: "px"
    readonly property real ratio: l.wide / l.high
    function per(vertical) { return { px: 1, percent: (vertical ? l.high : l.wide) / 100, mm: dpi / 25.4, cm: dpi / 2.54, inch: dpi }[unit] }
    function shown(v, vertical) { const n = v / per(vertical); return unit === "px" ? String(Math.round(n)) : String(Math.round(n * 100) / 100) }
    function read(t) { const n = Number(t.replace(",", ".")); return n > 0 && isFinite(n) ? n : 0 }
    function put(t, vertical) {
        const n = read(t)
        if (!n) return
        if (!redo) { if (unit === "px" || unit === "percent") return; dpi = Math.round((vertical ? h : w) / (n * per(vertical) / dpi) * 100) / 100; return }
        if (vertical) { h = n * per(true); if (even) w = h * ratio } else { w = n * per(false); if (even) h = w / ratio }
    }
    wide: 440
    title: many ? "Adjust Size of " + space.picks.length + " Images" : "Adjust Size"
    readonly property bool fine: Math.round(w) >= 1 && Math.round(h) >= 1 && w <= 32000 && h <= 32000 && w * h <= 2.5e8
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Apply", accent: true, off: !fine }]
    onCancelled: open = false
    onPressed: id => {
        if (id) {
            if (across.input.activeFocus) put(across.text, false)
            if (down.input.activeFocus) put(down.text, true)
            const same = Math.round(w) === Math.round(l.wide) && Math.round(h) === Math.round(l.high)
            if (!redo || same) { if (Math.abs(dpi - l.dpi) > 0.01) folio.apply(space.leaves(), "resolution", { dpi: dpi }) }
            else folio.apply(space.leaves(), "scale", many ? { part: w / l.wide, dpi: dpi } : { width: Math.round(w), height: Math.round(h), dpi: dpi })
        }
        open = false
    }
    Column {
        width: parent.width
        spacing: 10
        Pair { look: sheet.look; label: "Units"; Segments { width: parent.width; look: sheet.look; items: [{ id: "px", label: "Pixels" }, { id: "percent", label: "Percent" }, { id: "mm", label: "mm" }, { id: "cm", label: "cm" }, { id: "inch", label: "Inches" }]; chosen: sheet.unit; onPicked: id => sheet.unit = id } }
        Field { id: across; width: parent.width; look: sheet.look; label: "Width"; lead: 110; text: sheet.shown(sheet.w, false); input.onEditingFinished: { sheet.put(text, false); text = Qt.binding(() => sheet.shown(sheet.w, false)) } onSubmitted: sheet.submit() }
        Field { id: down; width: parent.width; look: sheet.look; label: "Height"; lead: 110; text: sheet.shown(sheet.h, true); input.onEditingFinished: { sheet.put(text, true); text = Qt.binding(() => sheet.shown(sheet.h, true)) } onSubmitted: sheet.submit() }
        Field { id: fineness; width: parent.width; look: sheet.look; label: "Resolution"; lead: 110; text: String(Math.round(sheet.dpi * 100) / 100); input.onEditingFinished: { const n = sheet.read(text); if (n >= 1 && n <= 9600) { if (sheet.unit !== "px" && sheet.unit !== "percent" && sheet.redo) { sheet.w *= n / sheet.dpi; sheet.h *= n / sheet.dpi } sheet.dpi = n } text = Qt.binding(() => String(Math.round(sheet.dpi * 100) / 100)) } onSubmitted: sheet.submit() }
        Check { width: parent.width; look: sheet.look; text: "Scale Proportionally"; on: sheet.even; onToggled: on => { sheet.even = on; if (on) sheet.h = sheet.w / sheet.ratio } }
        Check { width: parent.width; look: sheet.look; text: "Resample Image"; on: sheet.redo; onToggled: on => { sheet.redo = on; if (!on) { sheet.w = sheet.l.wide; sheet.h = sheet.l.high; if (sheet.unit === "px" || sheet.unit === "percent") sheet.unit = "cm" } } }
        Text { width: parent.width; wrapMode: Text.Wrap; text: !sheet.fine ? "This size is too large." : Math.round(sheet.w) + " × " + Math.round(sheet.h) + " pixels, " + (sheet.w / sheet.dpi * 2.54).toFixed(1) + " × " + (sheet.h / sheet.dpi * 2.54).toFixed(1) + " cm on paper" + (sheet.w > sheet.l.wide * 1.01 ? ". Enlarging does not add detail." : ""); color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
