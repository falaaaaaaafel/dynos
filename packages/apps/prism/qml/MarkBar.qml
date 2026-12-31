pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "Crop.js" as Crop
import "Menus.js" as Menus

// The tools to mark up, below the title: left what one does, right how it will look. While something is cropped, or a part of a picture
// is chosen, it has what belongs to that.
Item {
    id: bar
    required property var look
    required property var space
    readonly property var now: space.now
    readonly property var bench: space.bench
    readonly property var style: bench ? bench.style : ({})
    readonly property string kind: now.chosen ? now.kind : now.tool // what the style belongs to
    readonly property bool lined: ["pen", "sketch", "marker", "line", "arrow", "rect", "oval", "polygon", "star", "speech", "loupe", "length", "angle"].indexOf(kind) >= 0
    readonly property bool filled: ["rect", "oval", "polygon", "star", "speech", "text"].indexOf(kind) >= 0
    readonly property bool wordy: ["text", "speech", "stamp", "length", "angle", "step"].indexOf(kind) >= 0
    readonly property bool coloured: kind !== "" && ["spot", "redact", "picture", "hand"].indexOf(kind) < 0 && kind.indexOf("area") !== 0
    implicitHeight: 44
    property string shape: "rect"         // used last: the button has its picture
    property string measure: "length"
    property string pen: "pen"
    property string word: "highlight"
    property string choice: "area-rect"

    component Tool: ToolButton {
        id: tool
        property string id_: ""
        look: bar.look
        flat: true
        on: bar.now.tool === id_ && id_ !== ""
        onClicked: bar.space.run("tool:" + id_)
    }
    component Gap: Item { width: 9; height: 32; Rectangle { anchors.centerIn: parent; width: 1; height: 20; color: bar.look.line } }
    function choose(item, ids, then) { const p = item.mapToItem(null, 0, item.height + 6); space.popup(ids.map(id => ({ id: id, label: (Menus.TOOLS.find(t => t[0] === id) || [id, { "area-rect": "Rectangular Selection", "area-oval": "Elliptical Selection", "area-lasso": "Lasso Selection", "area-wand": "Instant Alpha" }[id]])[1], checked: now.tool === id })), p.x, p.y, id => { then(id); bar.space.run(bar.now.tool === id ? "" : "tool:" + id) }) }

    Rectangle { anchors.fill: parent; color: bar.look.dark ? "#1e1e20" : "#ffffff" }
    Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: bar.look.line }

    Flickable {
        id: strip
        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
        contentWidth: Math.max(width, row.width)
        clip: true
        visible: !bar.space.cropping
        Row {
            id: row
            y: 6
            x: Math.max(0, (strip.width - width) / 2)
            spacing: 2
            Tool { mark: "mouse-pointer"; hint: "Select"; on: bar.now.tool === ""; onClicked: bar.space.run("tool:") }
            Tool { id: areas; visible: bar.now.picture; mark: ({ "area-oval": "oval", "area-lasso": "lasso", "area-wand": "wand-sparkles" })[bar.choice] || "square"; folds: true; hint: "Selection Tools"; on: bar.now.tool.indexOf("area") === 0; onClicked: bar.choose(areas, ["area-rect", "area-oval", "area-lasso", "area-wand"], id => bar.choice = id) }
            Gap {}
            Tool { id_: "sketch"; mark: "sketch"; hint: "Sketch (Recognizes Shapes)" }
            Tool { id: pens; id_: bar.pen; mark: bar.pen === "pen" ? "pencil-line" : "marker"; folds: true; hint: "Draw"; onClicked: bar.choose(pens, ["pen", "marker"], id => bar.pen = id) }
            Tool { id: words; id_: bar.word; mark: bar.word; folds: true; hint: "Highlight"; onClicked: bar.choose(words, ["highlight", "underline", "strike"], id => bar.word = id) }
            Tool { id_: "text"; mark: "type"; hint: "Text" }
            Tool { id_: "note"; mark: "message-circle"; hint: "Note" }
            Tool { id: shapes; id_: bar.shape; mark: bar.shape; folds: true; hint: "Shapes"; onClicked: bar.choose(shapes, ["line", "arrow", "rect", "oval", "polygon", "star", "speech", "loupe", "spot", "step"], id => bar.shape = id) }
            Tool { id: signs; id_: "sign"; mark: "sign"; folds: true; hint: "Sign"; onClicked: bar.space.style("sign", signs) }
            Tool { id: stamps; id_: "stamp"; mark: "stamp"; folds: true; hint: "Stamp"; onClicked: bar.space.style("stamp", stamps) }
            Tool { id: ticks; id_: "tick"; mark: "check"; folds: true; hint: "Checkmark"; onClicked: bar.space.style("tick", ticks) }
            Tool { id_: "redact"; mark: "redact"; hint: "Redact"; enabled: bar.now.change }
            Tool { id: sizes; id_: bar.measure; mark: bar.measure === "length" ? "ruler" : "angle"; folds: true; hint: "Measure"; onClicked: bar.choose(sizes, ["length", "angle"], id => bar.measure = id) }
            Gap { visible: bar.coloured || bar.kind === "spot" || bar.kind === "picture" }
            ToolButton { id: line; visible: bar.coloured; look: bar.look; flat: true; folds: true; hint: "Border Color"; onClicked: bar.space.style("line", line); Swatch { anchors { centerIn: parent; horizontalCenterOffset: -4 } look: bar.look; ring: bar.filled && bar.kind !== "text"; colour: bar.style.line || "transparent" } }
            ToolButton { id: fill; visible: bar.filled; look: bar.look; flat: true; folds: true; hint: "Fill Color"; onClicked: bar.space.style("fill", fill); Swatch { anchors { centerIn: parent; horizontalCenterOffset: -4 } look: bar.look; colour: bar.style.fill || "transparent" } }
            ToolButton { id: width_; visible: bar.lined || bar.coloured || bar.kind === "spot" || bar.kind === "picture"; look: bar.look; flat: true; folds: true; mark: "width"; hint: "Shape Style"; onClicked: bar.space.style("width", width_) }
            ToolButton { id: letters; visible: bar.wordy; look: bar.look; flat: true; folds: true; mark: "case-sensitive"; hint: "Text Style"; onClicked: bar.space.style("font", letters) }
            Gap { visible: bar.now.area }
            Repeater {
                model: bar.now.area ? [["crop-area", "crop", "Crop to Selection"], ["cut-out", "scissors", "Crop to Shape"], ["erase", "trash-2", "Erase"], ["blur", "ink", "Blur"], ["pixelate", "layout-grid", "Pixelate"], ["opposite", "contrast", "Invert Selection"]] : []
                ToolButton { required property var modelData; look: bar.look; flat: true; mark: modelData[1]; hint: modelData[2]; onClicked: bar.space.run(modelData[0]) }
            }
            ToolButton { id: near; visible: bar.now.tool === "area-wand"; look: bar.look; flat: true; folds: true; mark: "sliders-horizontal"; hint: "Tolerance"; onClicked: bar.space.style("wand", near) }
        }
    }
    Scroller { visible: strip.visible; anchors.fill: strip; view: strip; sideways: true }

    // ---- while something is cropped ------------------------------------------------------------------------------------------------
    readonly property var crop: space.crop
    readonly property var leaf: space.folio ? (space.folio.version, space.folio.leafFacts(space.folio.currentLeaf)) : ({})
    function put(some) { space.crop = Object.assign({}, crop, some) }
    Flickable {
        id: cuts
        anchors { fill: parent; leftMargin: 10; rightMargin: 10 }
        visible: bar.space.cropping
        contentWidth: Math.max(width, all.width)
        clip: true
        Row {
            id: all
            y: 6
            x: Math.max(0, (cuts.width - width) / 2)
            spacing: 8
            GlassButton { id: ratio; look: bar.space.plain; visible: bar.crop !== null && !bar.crop.free; text: "Aspect Ratio: " + (Menus.RATIOS.find(r => r[0] === bar.shaped) || ["", "Freeform"])[1]; onClicked: { const p = mapToItem(null, 0, height + 6); bar.space.popup(Menus.RATIOS.map(r => ({ id: r[0], label: r[1], checked: r[0] === bar.shaped })).concat([{ line: true }, { id: "lies", label: "Rotate Aspect Ratio" }]), p.x, p.y, id => bar.shapeTo(id)) } }
            Text { visible: angle.visible; anchors.verticalCenter: parent.verticalCenter; text: "Straighten"; color: bar.look.text; font { family: bar.look.font; pixelSize: 13 } }
            Slide { id: angle; visible: bar.now.picture && bar.crop !== null && !bar.crop.free; anchors.verticalCenter: parent.verticalCenter; width: 150; look: bar.look; rest: 0; name: "Straighten"; from: -45; to: 45; step: 0.1; value: bar.crop ? -bar.crop.angle : 0; onMoved: v => bar.space.crop = Crop.straightened(bar.crop, -(Math.abs(v) < 0.6 ? 0 : Math.round(v * 10) / 10), bar.leaf.wide, bar.leaf.high) }
            Text { visible: angle.visible; anchors.verticalCenter: parent.verticalCenter; width: 44; text: (bar.crop ? -bar.crop.angle : 0).toFixed(1) + "°"; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
            ToolButton { visible: bar.now.picture; look: bar.look; mark: "perspective"; hint: "Correct Perspective"; on: bar.crop !== null && bar.crop.free; onClicked: bar.space.crop = Object.assign(Crop.whole(bar.leaf.wide, bar.leaf.high), { free: !on, q: [[0.08, 0.08], [0.92, 0.08], [0.92, 0.92], [0.08, 0.92]].map(p => ({ x: p[0] * bar.leaf.wide, y: p[1] * bar.leaf.high })) }) }
            GlassButton { look: bar.space.plain; text: "Cancel"; onClicked: bar.space.endCrop() }
            GlassButton { look: bar.space.plain; text: bar.space.picks.length > 1 && bar.now.pdf ? "Crop " + bar.space.picks.length + " Pages" : "Crop"; accent: true; onClicked: bar.space.run("crop-do") }
        }
    }
    Scroller { visible: cuts.visible; anchors.fill: cuts; view: cuts; sideways: true }
    property string shaped: "0"
    onCropChanged: if (crop === null) shaped = "0"
    function shapeTo(id) {
        const W = leaf.wide, H = leaf.high
        if (id === "lies") { if (crop.ratio) space.crop = Crop.shaped(Object.assign({}, crop, { lies: true }), 1 / crop.ratio, W, H); return }
        shaped = id
        space.crop = Crop.shaped(Object.assign({}, crop, { lies: id === "own" }), id === "own" ? W / H : Number(id), W, H)
    }
}
