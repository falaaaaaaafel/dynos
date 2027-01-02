pragma ComponentBehavior: Bound
import QtQuick

// Several files from one: every few pages, at each chapter, or at the bookmarks.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    readonly property string base: folio.title.replace(/\.[^.]*$/, "")
    readonly property var chapters: folio.outline.filter(h => h.depth === 0 && h.index >= 0)
    readonly property var marks: space.now.bookmarks
    property string how: "count"
    readonly property int every: Math.max(1, parseInt(each.text) || 1)
    readonly property var parts: {
        const n = folio.count, all = []
        if (how === "count") { for (let i = 0; i < n; i += every) { const to = Math.min(n - 1, i + every - 1); all.push({ from: i, to: to, name: base + " " + (i + 1) + (to > i ? "–" + (to + 1) : "") }) } return all }
        const starts = (how === "chapters" ? chapters.map(c => [c.index, c.title]) : marks.map(m => [m.index, m.name])).filter((s, i, l) => i === 0 || l[i - 1][0] !== s[0])
        if (starts.length && starts[0][0] > 0) starts.unshift([0, base])
        starts.forEach((s, i) => all.push({ from: s[0], to: (i + 1 < starts.length ? starts[i + 1][0] : n) - 1, name: s[1] }))
        return all
    }
    wide: 460
    title: "Split PDF"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Split…", accent: true, off: parts.length < 2 }]
    onCancelled: open = false
    onPressed: id => { open = false; if (!id) return; const p = parts, f = folio, start = space.prism.suggested(f, "pdf"); space.prism.chooser.folder("Split To", start.slice(0, start.lastIndexOf("/")), urls => f.split(urls[0], p)) }
    Column {
        width: parent.width
        spacing: 10
        Segments { width: parent.width; look: sheet.look; items: [{ id: "count", label: "By Page Count" }, { id: "chapters", label: "By Chapter", off: sheet.chapters.length < 2 }, { id: "marks", label: "By Bookmark", off: sheet.marks.length < 1 }]; chosen: sheet.how; onPicked: id => sheet.how = id }
        Field { id: each; visible: sheet.how === "count"; width: parent.width; look: sheet.look; label: "Pages per File"; lead: 130; text: "1"; onSubmitted: sheet.submit() }
        Text { width: parent.width; wrapMode: Text.Wrap; maximumLineCount: 6; elide: Text.ElideRight; textFormat: Text.PlainText; text: sheet.parts.length < 2 ? "This makes only one file." : sheet.parts.length + " files: " + sheet.parts.slice(0, 5).map(p => "“" + p.name + "”").join(", ") + (sheet.parts.length > 5 ? " and more." : "."); color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
