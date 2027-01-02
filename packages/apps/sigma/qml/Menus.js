.pragma library
.import "Sum.js" as Sum

// The menus of Sigma, for the island. `id` is what Main.qml does with it; `s` is the calculator as it is now.
const LINE = { line: true }

function modes(s) { return [{ id: "basic", label: "Basic", key: "⌘1", checked: !s.science }, { id: "science", label: "Scientific", key: "⌘2", checked: s.science }] }
function button(s) {                      // what the button at the right of the bar opens
    return modes(s).concat([LINE, { id: "convert", label: "Convert", checked: s.converts }, { id: "tape", label: "History", checked: s.tape }, LINE, { label: "Constants", items: constants() }])
}
function constants() { return Sum.NAMES.map(n => ({ id: "constant:" + n.sign, label: n.name, key: n.sign })) }
function units(chosen) {                  // all that can be converted, by what it measures
    return Object.keys(Sum.UNITS).map(kind => ({ label: kind, items: Object.keys(Sum.UNITS[kind]).map(u => ({ id: u, label: u, checked: u === chosen })) }))
}
function all(s) {
    return [
        { title: "File", items: [{ id: "close", label: "Close Window", key: "⌘W" }] },
        { title: "Edit", items: [
            { id: "copy", label: "Copy", key: "⌘C", off: s.line === "" || undefined }, { id: "paste", label: "Paste", key: "⌘V" }, LINE,
            { id: "last", label: "Use Last Result", off: s.history.length === 0 || undefined }, { id: "clear", label: "Clear", key: "⎋", off: s.line === "" || undefined }] },
        { title: "View", items: modes(s).concat([LINE, { id: "tape", label: s.tape ? "Hide History" : "Show History", key: "⌘T" }, LINE,
            { id: "degrees", label: "Degrees", checked: s.degrees }, { id: "radians", label: "Radians", checked: !s.degrees }]) },
        { title: "Convert", items: [{ id: "convert", label: "Convert Units", key: "⇧⌘C", checked: s.converts }, LINE].concat(Object.keys(Sum.UNITS).map(kind => ({ id: "kind:" + kind, label: kind, checked: s.converts && s.kind === kind }))) },
        { title: "Constants", items: constants() },
        { title: "History", items: s.history.slice(0, 12).map((h, i) => ({ id: "again:" + i, label: h.sum + " = " + h.shown }))
            .concat(s.history.length ? [LINE] : [], [{ id: "forget", label: "Clear History", off: s.history.length === 0 || undefined }]) }
    ]
}
