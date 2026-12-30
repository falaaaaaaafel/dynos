.pragma library
.import "units.js" as Units

// The menu under the pointer: what can be done with what lies there.
function items(pane, kind, text) {
    var term = pane.term, chosen = term.selected, out = []
    var line = { line: true }, units = Units.others(chosen || text)
    if (kind === "link") out.push({ label: "Open Link", glyph: "globe", act: function () { term.opened(kind, text, 0, 0) } }, { label: "Copy Link", act: function () { pane.copy(text) } }, line)
    if (kind === "file") out.push({ label: "Open", glyph: "folder", act: function () { term.opened(kind, text, 0, 0) } }, { label: "Copy Path", act: function () { pane.copy(text) } }, line)
    if (units.length) {
        out.push({ label: chosen || text, heading: true })
        units.slice(0, 5).forEach(function (u) { out.push({ label: u.text, act: function () { pane.copy(u.text) } }) })
        out.push(line)
    }
    return out.concat([
        { id: "copy", label: "Copy", key: "⌘C", off: chosen === "" }, { id: "copyColours", label: "Copy with Colours", key: "⌥⌘C", off: chosen === "" }, { id: "paste", label: "Paste", key: "⌘V" }, line,
        { id: "right", label: "Split Right", key: "⌘D" }, { id: "down", label: "Split Down", key: "⇧⌘D" }, line,
        { id: "clear", label: "Clear", key: "⌘K" }, { id: "close", label: "Close Pane", key: "⌘W" }])
}
