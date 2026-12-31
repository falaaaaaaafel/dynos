import QtQuick
import Prism

// One tab: a document with its place, its bookmarks and what is chosen of its pages.
FocusScope {
    id: tab
    required property var look
    required property Folio folio
    required property var space
    readonly property alias stage: stage
    readonly property bool here: space.doc === tab
    property bool table: false            // all its pages at once
    property var picks: []                // leaves, chosen in the side bar or on the contact sheet
    property var marks: []                // bookmarks: [{ leaf, name }]
    property var backs: []                // places one jumped away from
    property var aheads: []
    property string gone: ""              // what another program did to its file

    function place() { return { leaf: folio.currentLeaf, y: stage.glide.y } }
    function leaveMark() { backs = backs.concat([place()]).slice(-50); aheads = [] }
    function travel(from, to) {
        const p = from.pop()
        if (!p) return
        to.push(place())
        backs = backs.slice()
        aheads = aheads.slice()
        const i = folio.indexOf(p.leaf)
        if (i < 0) return
        stage.goTo(i)
        if (stage.flowing) stage.glide.glideTo(stage.glide.x, p.y)
    }
    function bookmarks() { return marks.map(m => ({ index: folio.indexOf(m.leaf), leaf: m.leaf, name: m.name })).filter(m => m.index >= 0).sort((a, b) => a.index - b.index) }
    function toggleMark(i) { const l = folio.leafAt(i); marks = marks.some(m => m.leaf === l) ? marks.filter(m => m.leaf !== l) : marks.concat([{ leaf: l, name: "Page " + folio.labelOf(i) }]); keep() }
    function keep() {
        if (folio.kind !== "pdf" || !folio.path || !stage.plan.at.length) return
        const p = stage.plan.at[folio.current]
        space.prism.keepPlace(folio.path, { index: folio.current, y: p && stage.flowing ? (stage.glide.y + stage.above - p.y) / p.z : 0, fit: stage.fit, zoom: stage.zoom / stage.hundred, flowing: stage.flowing, two: stage.two, cover: stage.cover, bookmarks: bookmarks().map(b => ({ index: b.index, name: b.name })) })
    }
    // What there is to come back to after a restart; also after one that left no time to keep the place.
    readonly property var files: folio.kind === "pdf" ? [folio.path] : (folio.version, Array.from({ length: folio.count }, (_, i) => folio.data(folio.index(i, 0), 265)))
    readonly property var held: ({ files: files.filter(f => f), at: folio.path, index: folio.current, pdf: folio.kind === "pdf", here: here })
    function restore() {
        const p = folio.kind === "pdf" && folio.path ? space.prism.place(folio.path) : {}
        if (p.index === undefined) return
        if (p.flowing !== undefined) stage.flowing = p.flowing
        if (p.two !== undefined) stage.two = p.two
        if (p.cover !== undefined) stage.cover = p.cover
        if (p.fit !== undefined) stage.fit = p.fit
        if (!stage.fit && p.zoom > 0) stage.setZoom(p.zoom * stage.hundred); else stage.resized()
        marks = (p.bookmarks || []).map(b => ({ leaf: folio.leafAt(b.index), name: b.name })).filter(b => b.leaf > 0)
        if (p.index > 0 || p.y > 0) stage.goTo(Math.min(folio.count - 1, p.index), p.y > 0 ? p.y + (stage.height - stage.above - stage.below) * 0.25 / stage.zoom : undefined, true)
    }
    Component.onCompleted: { stage.bench.restyle(space.styles); Qt.callLater(restore) }
    Component.onDestruction: keep()
    onHereChanged: if (here) space.rest(); else keep()

    Connections {
        target: tab.folio
        function onSaid(title, text) { tab.space.said(title, text) }
        function onSaved(path) { tab.space.saved(tab.folio, path); tab.gone = "" }
        function onExported(paths) { tab.space.exported(paths) }
        function onLaid() { const left = tab.picks.filter(l => tab.folio.indexOf(l) >= 0); if (left.length !== tab.picks.length) tab.picks = left }
        function onWordsRead(leaf) { if (tab.here && leaf === tab.folio.currentLeaf) tab.space.wordsCame() }
    }
    Connections { target: tab.stage.bench; function onStyleChanged() { tab.space.styled(tab.stage.bench) } }
    Stage { id: stage; anchors.fill: parent; look: tab.look; folio: tab.folio; space: tab.space; above: tab.space.above; below: tab.space.below; visible: !tab.table; focus: true }
    Loader { anchors.fill: parent; active: tab.table && stage.awake; sourceComponent: ContactSheet { focus: true; look: tab.look; doc: tab; space: tab.space; above: tab.space.above; below: tab.space.below } }
}
