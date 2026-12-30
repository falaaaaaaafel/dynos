.pragma library

// The menus of Sigma, for the island. `id` is what Main.qml does with it; `s` is the calculator as it is now.
const LINE = { line: true }

function all(s) {
    return [
        { title: "File", items: [{ id: "close", label: "Close Window", key: "⌘W" }] },
        { title: "Edit", items: [
            { id: "copy", label: "Copy", key: "⌘C", off: s.line === "" || undefined }, { id: "paste", label: "Paste", key: "⌘V" }, LINE,
            { id: "last", label: "Use Last Result", off: s.history.length === 0 || undefined }, { id: "clear", label: "Clear", key: "⎋", off: s.line === "" || undefined }] },
        { title: "View", items: [
            { id: "basic", label: "Basic", key: "⌘1", checked: !s.science }, { id: "science", label: "Scientific", key: "⌘2", checked: s.science }, LINE,
            { id: "tape", label: "History", key: "⌘T", checked: s.tape }] },
        { title: "Angles", items: [{ id: "degrees", label: "Degrees", checked: s.degrees }, { id: "radians", label: "Radians", checked: !s.degrees }] },
        { title: "History", items: s.history.slice(0, 12).map((h, i) => ({ id: "again:" + i, label: h.sum + " = " + h.shown }))
            .concat(s.history.length ? [LINE] : [], [{ id: "forget", label: "Clear History", off: s.history.length === 0 || undefined }]) }
    ]
}
