pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look/Corner.js" as Corner
import Prism
import "../../shell/kit"
import "../../shell/look"

// Light and colour of a picture. The sliders show at once what they do; when they rest it is one step that can be undone.
Item {
    id: panel
    required property var look
    required property var space
    readonly property var folio: space.folio
    readonly property double leaf: folio ? folio.currentLeaf : 0
    readonly property var set_: { if (!folio) return ({}); folio.version; return folio.leafFacts(leaf).light || ({}) }
    property var best: ({})               // what is best for its levels, as far as counting can tell
    property var hand: null               // what the sliders say while they are moved
    property QtObject from: null          // and of which document and pictures: the next one may be there before they rest
    property var whose: ({})
    readonly property var light: hand || set_
    readonly property var kinds: [
        ["exposure", "Exposure", -3, 3, 0], ["contrast", "Contrast", -1, 1, 0], ["highlights", "Highlights", -1, 1, 0], ["shadows", "Shadows", -1, 1, 0],
        ["saturation", "Saturation", -1, 1, 0], ["warmth", "Temperature", -1, 1, 0], ["tint", "Tint", -1, 1, 0], ["sepia", "Sepia", 0, 1, 0], ["sharpness", "Sharpness", 0, 1, 0]]
    readonly property var levels: [["black", "Black Point", 0, 0.9, 0], ["middle", "Midtones", 0.3, 3, 1], ["white", "White Point", 0.1, 1, 1]]
    function value(k) { const v = light[k[0]]; return v === undefined ? k[4] : v }
    function put(some) { hand = Object.assign({}, light, some); from = folio; whose = { leaf: leaf, all: space.leaves() }; folio.preview(leaf, hand); counts.restart(); rest.restart() }
    function keep() { rest.stop(); if (!hand) return; const l = hand; hand = null; if (from) { from.preview(whose.leaf, {}); from.apply(whose.all, "light", l, "light") } }
    onLeafChanged: { keep(); counts.restart() }
    Component.onDestruction: keep()
    Timer { id: rest; interval: 350; onTriggered: panel.keep() }
    Timer { id: counts; interval: 30; running: true; onTriggered: if (panel.folio) panel.folio.weigh(panel.leaf, panel.hand || {}) }
    Connections { target: panel.folio; function onChanged() { counts.restart() } function onWeighed(leaf, counts_, levels) { if (leaf === panel.leaf) { hill.counts = counts_; panel.best = levels } } }

    component Line: Item {
        id: row
        property var kind: []
        readonly property real now: panel.value(kind)
        width: parent ? parent.width : 0
        height: 36
        Text { text: row.kind[1]; color: panel.look.text; font { family: panel.look.font; pixelSize: 12 } }
        Text { anchors.right: parent.right; text: row.kind[0] === "exposure" ? (row.now > 0 ? "+" : "") + row.now.toFixed(2) + " EV" : row.kind[0] === "middle" ? row.now.toFixed(2) : Math.round(row.now * 100); color: Math.abs(row.now - row.kind[4]) > 0.001 ? panel.look.text : panel.look.quiet; font { family: panel.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
        Slide { y: 16; width: parent.width; look: panel.look; name: row.kind[1]; from: row.kind[2]; to: row.kind[3]; rest: row.kind[4] === row.kind[2] || row.kind[0] === "white" ? row.kind[2] : row.kind[4]; value: row.now; onMoved: v => { const close = Math.abs(v - row.kind[4]) < (row.kind[3] - row.kind[2]) * 0.012; panel.put({ [row.kind[0]]: close ? row.kind[4] : v }) } }
    }
    Flickable {
        id: view
        anchors { fill: parent; leftMargin: 1 }
        topMargin: panel.space.frame.barHeight
        contentHeight: column.height + 2 * Corner.PAD
        clip: true
        Column {
            id: column
            x: Corner.PAD
            y: Corner.PAD
            width: view.width - 2 * Corner.PAD
            spacing: 6
            Rectangle {
                width: parent.width
                height: 96
                radius: 8
                color: panel.look.dark ? "#141416" : "#f4f4f6"
                HillItem { id: hill; anchors { fill: parent; margins: 6 } dark: panel.look.dark }
            }
            Repeater { model: panel.levels; Line { required property var modelData; kind: modelData } }
            Item { width: 1; height: 2 }
            Repeater { model: panel.kinds; Line { required property var modelData; kind: modelData } }
            Item { width: 1; height: 4 }
            Row {
                spacing: 8
                GlassButton { look: panel.space.plain; text: "Auto Levels"; enabled: panel.best.white !== undefined; onClicked: { panel.put(panel.best); panel.keep() } }
                GlassButton { look: panel.space.plain; text: "Reset All"; enabled: Object.keys(panel.light).length > 0; onClicked: { panel.put({ exposure: 0, contrast: 0, highlights: 0, shadows: 0, black: 0, middle: 1, white: 1, warmth: 0, tint: 0, saturation: 0, sepia: 0, sharpness: 0 }); panel.keep() } }
            }
            Text { visible: panel.space.picks.length > 1; topPadding: 4; width: parent.width; wrapMode: Text.Wrap; text: "Applies to the " + panel.space.picks.length + " selected images."; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11 } }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
