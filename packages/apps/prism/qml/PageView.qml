pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// One page on the Stage, with what lies over it: found and chosen words, fields to fill in, the handles of what is chosen.
Item {
    id: page
    required property int at              // -1: this one rests
    required property Item stage
    required property var look
    readonly property var folio: stage.folio
    readonly property var bench: stage.bench
    readonly property var p: at >= 0 && stage.plan.at[at] || null
    readonly property real leaf: { folio.version; return at >= 0 ? folio.leafAt(at) : 0 }
    readonly property real k: p ? p.z : 1
    readonly property bool works: bench.leaf === leaf && leaf > 0
    visible: p !== null
    x: p ? stage.whole(p.x) : 0
    y: p ? stage.whole(p.y) : 0
    width: p ? p.w : 0
    height: p ? p.h : 0

    Rectangle { visible: page.stage.pdf; anchors { fill: parent; margins: -1 } color: "#ffffff"; border { width: 1; color: page.look.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.13) } }
    Image {                               // see-through pictures lie on the usual squares
        visible: !page.stage.pdf && clearness.clear
        anchors.fill: parent
        fillMode: Image.Tile
        source: "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' width='16' height='16'><rect width='16' height='16' fill='" + (page.look.dark ? "%232c2c2f" : "%23ffffff") + "'/><path d='M0 0h8v8H0zM8 8h8v8H8z' fill='" + (page.look.dark ? "%23232326" : "%23ececef") + "'/></svg>"
        QtObject { id: clearness; readonly property bool clear: { page.folio.version; return page.at >= 0 && page.folio.leafFacts(page.leaf).clear === true } }
    }
    SheetItem {
        id: sheet
        anchors.fill: parent
        visible: !reel.active || reel.item.index < 0
        folio: page.folio
        leaf: page.leaf
        rev: { page.folio.version; return page.folio.revOf(page.leaf) }
        view: Qt.rect(Math.max(0, page.stage.glide.x - page.x), Math.max(0, page.stage.glide.y - page.y), Math.max(0, Math.min(page.width, page.stage.glide.x + page.stage.width - page.x) - Math.max(0, page.stage.glide.x - page.x)), Math.max(0, Math.min(page.height, page.stage.glide.y + page.stage.height - page.y) - Math.max(0, page.stage.glide.y - page.y)))
    }
    Loader {                              // a moving picture moves while it is played
        id: reel
        anchors.fill: parent
        active: page.stage.space.reeling && page.at === page.folio.current && page.at >= 0 && page.folio.leafFacts(page.leaf).moving === true
        sourceComponent: Reel { folio: page.folio; leaf: page.leaf; Component.onCompleted: page.stage.space.reel = this; Component.onDestruction: if (page.stage.space.reel === this) page.stage.space.reel = null }
    }
    Text { visible: sheet.trouble !== ""; anchors.centerIn: parent; width: parent.width - 40; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: sheet.trouble; color: page.look.quiet; font { family: page.look.font; pixelSize: 13 } }

    function colourAt(x, y) { return sheet.colourAt(x * k, y * k) }

    // ---- words ------------------------------------------------------------------------------------------------------------------
    property var hits: []
    property var picked: []
    function search() { hits = p && folio.finder.text !== "" ? folio.finder.marks(leaf) : [] }
    function select() { picked = p && bench.hasText ? bench.textMarks(leaf) : [] }
    onLeafChanged: { search(); select() }
    Connections { target: page.folio.finder; function onChanged() { page.search() } function onCurrentChanged() { page.search() } }
    Connections { target: page.bench; function onTextChanged() { page.select() } }
    Repeater {
        model: page.hits
        Rectangle { required property var modelData; x: modelData.x * page.k - 1; y: modelData.y * page.k - 1; width: modelData.width * page.k + 2; height: modelData.height * page.k + 2; radius: 2; color: modelData.now ? Qt.rgba(1, 0.55, 0, 0.42) : Qt.rgba(1, 0.86, 0, 0.36); border { width: modelData.now ? 1.5 : 0; color: Qt.rgba(0.85, 0.4, 0, 0.9) } }
    }
    Repeater {
        model: page.picked
        Rectangle { required property var modelData; x: modelData.x * page.k; y: modelData.y * page.k; width: modelData.width * page.k; height: modelData.height * page.k; color: Qt.alpha(page.look.accent, 0.3) }
    }

    // ---- fields -------------------------------------------------------------------------------------------------------------------
    Repeater {
        model: { page.folio.version; return page.p && page.stage.pdf && page.folio.facts.form && !page.stage.space.marking ? page.folio.fields(page.leaf) : [] }
        FieldView { page: page; look: page.look }
    }

    // ---- what the hands are doing ----------------------------------------------------------------------------------------------------
    AreaItem { visible: page.works && page.bench.area.leaf !== undefined; anchors.fill: parent; folio: page.folio; area: visible ? page.bench.area : ({}); tint: page.look.accent }
    Repeater {
        model: page.works ? page.bench.guides : []
        Rectangle { required property var modelData; x: Math.min(modelData.x1, modelData.x2) * page.k; y: Math.min(modelData.y1, modelData.y2) * page.k; width: Math.max(1, Math.abs(modelData.x2 - modelData.x1) * page.k); height: Math.max(1, Math.abs(modelData.y2 - modelData.y1) * page.k); color: "#ff9500" }
    }
    Rectangle { readonly property var b: page.works ? page.bench.band : ({}); visible: b.width !== undefined; x: (b.x || 0) * page.k; y: (b.y || 0) * page.k; width: (b.width || 0) * page.k; height: (b.height || 0) * page.k; color: Qt.alpha(page.look.accent, 0.12); border { width: 1; color: page.look.accent } }
    Item {                                // around what is chosen
        id: frame
        readonly property var f: page.works ? page.bench.frame : ({})
        visible: f.width !== undefined && !f.line && page.bench.editing.id === undefined
        x: (f.x || 0) * page.k
        y: (f.y || 0) * page.k
        width: (f.width || 0) * page.k
        height: (f.height || 0) * page.k
        rotation: f.turn || 0
        Rectangle { anchors { fill: parent; margins: -1 } color: "transparent"; border { width: 1; color: Qt.alpha(page.look.accent, 0.85) } }
    }
    Repeater {
        model: page.works ? page.bench.handles : []
        Rectangle {
            required property var modelData
            readonly property bool own: modelData.shape === "move"
            readonly property bool turns: modelData.shape === "turn"
            width: turns ? 16 : 10
            height: width
            radius: width / 2
            x: modelData.x * page.k - width / 2
            y: modelData.y * page.k - height / 2
            color: own ? "#ffcc00" : "#ffffff"
            border { width: 1.5; color: own ? "#8a6d00" : page.look.accent }
            Glyph { visible: parent.turns; anchors.centerIn: parent; name: "rotate-cw"; size: 10; line: 3; color: page.look.accent }
        }
    }
    Rectangle {                           // the numbers of what is being drawn
        visible: page.works && page.bench.readout !== ""
        readonly property var f: page.works ? page.bench.frame : ({})
        x: Math.min(page.width, Math.max(0, page.stage.glide.x + page.stage.spot.x - page.x + 16))
        y: Math.max(0, page.stage.glide.y + page.stage.spot.y - page.y + 18)
        width: tells.implicitWidth + 14
        height: 22
        radius: Corner.free(height)
        color: Qt.rgba(0.1, 0.1, 0.11, 0.86)
        Text { id: tells; anchors.centerIn: parent; text: page.bench.readout; color: "#ffffff"; font { family: page.look.font; pixelSize: 11; weight: Font.Medium; features: ({ tnum: 1 }) } }
    }
    Loader { active: page.works && page.bench.editing.leaf === page.leaf; sourceComponent: Writing { page: page; look: page.look } }
    Loader { active: page.stage.space.cropping && page.at === page.folio.current && page.at >= 0; anchors.fill: parent; sourceComponent: CropBox { page: page; look: page.look; space: page.stage.space } }
}
