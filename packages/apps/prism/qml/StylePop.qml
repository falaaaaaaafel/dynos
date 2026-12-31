pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// How a mark looks, below the button that asked for it: colours, lines, letters, and what there is to put down.
Item {
    id: pop
    required property var look
    required property var space
    property bool open: false
    property string kind: ""              // "line", "fill", "width", "font", "sign", "stamp", "tick", "wand"
    readonly property var bench: space.bench
    readonly property var style: bench ? bench.style : ({})
    readonly property string of: bench ? bench.chosen ? bench.kind : bench.tool : ""
    readonly property bool there: grow.value > 0.01
    property real atX: 0
    property real atY: 0
    function show(what, x, y) { kind = what; atX = x; atY = y; open = true; forceActiveFocus() }
    function set(what, value) { bench.setStyle(what, value) }
    visible: there
    width: 236
    height: box.implicitHeight + 28
    x: Math.max(8, Math.min(parent.width - width - 8, atX - 10))
    y: Math.max(8, Math.min(parent.height - height - 8, atY))
    opacity: Math.min(1, grow.value)
    scale: 0.94 + 0.06 * grow.value
    transformOrigin: Item.Top
    Keys.onEscapePressed: { open = false; space.rest() }
    Body { id: grow; size: 90; material: pop.open ? Newton.GLASS : Newton.STEEL; fine: 0.002; goal: pop.open ? 1 : 0 }
    Pane { anchors.fill: parent; look: pop.look; radius: Corner.free(Math.min(width, height)); clear: 0.4 }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onWheel: w => w.accepted = true }

    component Words: Text { color: pop.look.quiet; font { family: pop.look.font; pixelSize: 11; weight: Font.DemiBold } }
    component Spot: Item {
        id: spot
        property color colour: "transparent"
        property bool chosen: false
        signal picked()
        width: 26
        height: 26
        activeFocusOnTab: true
        Accessible.role: Accessible.RadioButton
        Accessible.name: colour.a > 0 ? String(colour) : "None"
        Keys.onSpacePressed: picked()
        Rectangle { anchors { fill: parent; margins: -1 } radius: width / 2; color: "transparent"; border { width: spot.chosen || spot.activeFocus ? 2 : 0; color: pop.look.accent } }
        Swatch { anchors.centerIn: parent; size: 20; look: pop.look; colour: spot.colour }
        TapHandler { onTapped: spot.picked() }
    }
    // Rows of colours that are equally far apart to the eye: the same lightness and strength in OKLCH, only the hue goes round.
    readonly property var inks: ["#1d1d1f", "#6e6e73", "#aeaeb2", "#ffffff", "#e5332a", "#e8590c", "#f5a800", "#2f9e44", "#0b8f8f", "#1f6fd6", "#5f4bb6", "#c2347f", "#ffb3ad", "#ffd0a8", "#ffe14d", "#b7e4a0", "#a5e3e0", "#b4d4ff"]
    readonly property var none: ({ line: false, fill: true })
    Column {
        id: box
        x: 14
        y: 14
        width: pop.width - 28
        spacing: 9
        Loader { width: parent.width; active: pop.there; sourceComponent: ({ line: colours, fill: colours, width: lines, font: letters, sign: signs, stamp: stamps, tick: ticks, wand: wand })[pop.kind] || null }
    }
    Component {
        id: colours
        Column {
            spacing: 9
            readonly property color own: pop.style[pop.kind] || "transparent"
            Flow {
                width: parent.width
                spacing: 9
                Spot { visible: pop.kind === "fill"; chosen: parent.parent.own.a === 0; onPicked: pop.set("fill", "#00000000") }
                Repeater { model: pop.inks; Spot { required property string modelData; colour: modelData; chosen: Qt.colorEqual(parent.parent.own, modelData); onPicked: pop.set(pop.kind, modelData) } }
            }
            Field { width: parent.width; look: pop.look; label: "Hex"; lead: 40; text: String(parent.own).toUpperCase(); onSubmitted: { const c = text.trim().replace(/^#?/, "#"); if (/^#([0-9a-f]{3}|[0-9a-f]{6}|[0-9a-f]{8})$/i.test(c)) pop.set(pop.kind, c) } }
        }
    }
    component Line: Item {                // a name, a value, a slider
        id: row
        property string label: ""
        property string what: ""
        property real from: 0
        property real to: 1
        property var tell: v => String(Math.round(v * 10) / 10)
        width: parent ? parent.width : 0
        height: 36
        Text { text: row.label; color: pop.look.text; font { family: pop.look.font; pixelSize: 12 } }
        Text { anchors.right: parent.right; text: row.tell(slider.value); color: pop.look.quiet; font { family: pop.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
        Slide { id: slider; y: 16; width: parent.width; look: pop.look; name: row.label; from: row.from; to: row.to; value: pop.style[row.what] || 0; onMoved: v => pop.set(row.what, Math.round(v * 100) / 100) }
    }
    Component {
        id: lines
        Column {
            spacing: 8
            Line { visible: ["highlight", "underline", "strike", "text", "note", "stamp", "tick", "step", "sign", "spot", "picture"].indexOf(pop.of) < 0; label: "Width"; what: "width"; from: 0.5; to: pop.of === "marker" ? 40 : 20 }
            Line { label: "Opacity"; what: "opacity"; from: 0.05; to: 1; tell: v => Math.round(v * 100) + "%" }
            Line { visible: pop.of === "polygon" || pop.of === "star"; label: pop.of === "star" ? "Points" : "Sides"; what: "corners"; from: 3; to: 16; tell: v => String(Math.round(v)) }
            Line { visible: pop.of === "loupe" || pop.of === "star"; label: pop.of === "loupe" ? "Magnification" : "Depth"; what: "power"; from: pop.of === "loupe" ? 1.2 : 0.15; to: pop.of === "loupe" ? 6 : 0.95; tell: v => pop.of === "loupe" ? v.toFixed(1) + "×" : Math.round((1 - v) * 100) + "%" }
            Segments { visible: ["line", "arrow", "rect", "oval", "polygon", "star", "speech"].indexOf(pop.of) >= 0; width: parent.width; look: pop.look; items: [{ id: "0", label: "Solid" }, { id: "1", label: "Dashed" }, { id: "2", label: "Dotted" }]; chosen: String(pop.style.dash || 0); onPicked: id => pop.set("dash", Number(id)) }
            Segments { visible: pop.of === "arrow" || pop.of === "line"; width: parent.width; look: pop.look; items: [{ id: "0", label: "No Arrow" }, { id: "1", label: "One End" }, { id: "3", label: "Both Ends" }]; chosen: String(pop.style.ends || 0); onPicked: id => pop.set("ends", Number(id)) }
            Segments { visible: pop.of === "spot"; width: parent.width; look: pop.look; items: [{ id: "oval", label: "Oval" }, { id: "rect", label: "Rectangle" }]; chosen: pop.style.sign || "oval"; onPicked: id => pop.set("sign", id) }
            Check { visible: ["highlight", "underline", "strike", "spot"].indexOf(pop.of) < 0; width: parent.width; look: pop.look; text: "Shadow"; on: pop.style.shadow === true; onToggled: on => pop.set("shadow", on) }
        }
    }
    Component {
        id: letters
        Column {
            spacing: 8
            readonly property var usual: ["Inter", "Georgia", "Times New Roman", "Courier New", "DejaVu Sans Mono", "Noto Serif", "Liberation Serif", "Liberation Mono", "Comic Neue"]
            GlassButton { width: parent.width; look: pop.space.plain; text: pop.style.font || "Inter"; onClicked: { const p = mapToItem(null, 0, height + 6), all = Qt.fontFamilies().filter(f => f[0] !== "."), best = parent.usual.filter(f => all.indexOf(f) >= 0), keep = pop.kind; pop.space.popup(best.map(f => ({ id: f, label: f, checked: f === pop.style.font })).concat([{ line: true }], all.map(f => ({ id: f, label: f, checked: f === pop.style.font }))), p.x, p.y, id => pop.set("font", id)) } }
            Line { label: "Size"; what: "size"; from: 5; to: 96; tell: v => String(Math.round(v)) }
            Row {
                spacing: 6
                GlassButton { width: 34; look: pop.space.plain; glyph: "bold"; hint: "Bold"; on: pop.style.bold === true; onClicked: pop.set("bold", !on) }
                GlassButton { width: 34; look: pop.space.plain; glyph: "italic"; hint: "Italic"; on: pop.style.italic === true; onClicked: pop.set("italic", !on) }
                Segments { width: 150; height: 32; look: pop.look; items: [{ id: "0", label: "Left" }, { id: "1", label: "Center" }, { id: "2", label: "Right" }]; chosen: String(pop.style.align || 0); onPicked: id => pop.set("align", Number(id)) }
            }
        }
    }
    component Pick: Item {                // something to put on the page
        id: pick
        property bool chosen: false
        signal picked()
        default property alias inside: inner.data
        width: parent ? parent.width : 0
        height: 34
        activeFocusOnTab: true
        Accessible.role: Accessible.Button
        Keys.onSpacePressed: picked()
        Keys.onReturnPressed: picked()
        Rectangle { anchors.fill: parent; radius: Corner.free(height); color: air.hovered ? pop.look.hover : "transparent"; border { width: pick.activeFocus || pick.chosen ? 2 : 0; color: pop.look.accent } }
        Item { id: inner; anchors { fill: parent; leftMargin: 10; rightMargin: 10 } }
        HoverHandler { id: air }
        TapHandler { onTapped: pick.picked() }
    }
    function hold(tool, sign) { if (bench.chosen && bench.kind === tool) { set("sign", sign); return } bench.tool = tool; space.marking = true; set("sign", sign); open = false; space.rest() }
    Component {
        id: stamps
        Column { Repeater { model: pop.space.prism.stamps; Pick { required property var modelData; Accessible.name: modelData.title; chosen: pop.of === "stamp" && pop.style.sign === modelData.id; onPicked: pop.hold("stamp", modelData.id); Text { anchors.verticalCenter: parent.verticalCenter; width: parent.width; elide: Text.ElideRight; text: modelData.words || modelData.title; color: modelData.colour; font { family: pop.look.font; pixelSize: 13; weight: Font.Bold; letterSpacing: 0.4 } } } } }
    }
    Component {
        id: ticks
        Column { Repeater { model: pop.space.prism.ticks; Pick { required property var modelData; Accessible.name: modelData.title; chosen: pop.of === "tick" && pop.style.sign === modelData.id; onPicked: pop.hold("tick", modelData.id); Text { anchors.verticalCenter: parent.verticalCenter; text: modelData.title; color: pop.look.text; font { family: pop.look.font; pixelSize: 13 } } } } }
    }
    Component {
        id: signs
        Column {
            Repeater {
                model: pop.space.prism.signatures
                Pick {
                    id: one
                    required property var modelData
                    height: 52
                    Accessible.name: "Signature " + modelData.name
                    onPicked: { pop.open = false; pop.space.marking = true; pop.bench.setSignature(modelData); pop.bench.tool = "sign"; pop.space.notice("Click the page to place it.", ""); pop.space.rest() }
                    InkItem { anchors.verticalCenter: parent.verticalCenter; height: 40; width: Math.min(parent.width - 30, 40 * (one.modelData.ratio || 3)); ink: one.modelData; colour: pop.look.text }
                    GlassButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 26; height: 26; look: pop.look; flat: true; glyph: "x"; hint: "Remove"; onClicked: { const id = one.modelData.id; pop.open = false; pop.space.sure("Remove this signature?", "It is deleted from this computer. Documents that were signed with it do not change.", "Remove", () => pop.space.prism.removeSignature(id)) } }
                }
            }
            Pick { Accessible.name: "New Signature"; onPicked: { pop.open = false; pop.space.sheet("sign") } Text { anchors.verticalCenter: parent.verticalCenter; text: "New Signature…"; color: pop.look.text; font { family: pop.look.font; pixelSize: 13 } } }
        }
    }
    Component {
        id: wand
        Column {
            spacing: 8
            readonly property var a: pop.bench.area
            Item {
                width: parent.width
                height: 36
                Text { text: "Tolerance"; color: pop.look.text; font { family: pop.look.font; pixelSize: 12 } }
                Slide { y: 16; width: parent.width; look: pop.look; name: "Tolerance"; from: 0.005; to: 0.3; value: parent.parent.a.tolerance || 0.08; onMoved: v => { if (pop.bench.area.leaf !== undefined) pop.bench.setArea(Object.assign({}, pop.bench.area, { tolerance: v })) } }
            }
            Check { width: parent.width; look: pop.look; text: "Connected Areas Only"; on: parent.a.joined !== false; onToggled: on => { if (pop.bench.area.leaf !== undefined) pop.bench.setArea(Object.assign({}, pop.bench.area, { joined: on })) } }
        }
    }
}
