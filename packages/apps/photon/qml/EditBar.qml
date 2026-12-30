pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Menus.js" as Menus

// The bench on which a film is cut. It takes the place of the controls; the file itself is never touched.
Item {
    id: bench
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var cutter: player.cutter
    readonly property var film: cutter.film
    readonly property var mark: theatre.mark
    readonly property var piece: mark.kind === "clip" && film.pieces ? film.pieces[cutter.chosen] || null : null
    readonly property var title: mark.kind === "title" && film.titles ? film.titles[mark.index] || null : null
    readonly property var patch: mark.kind === "patch" && film.patches ? film.patches[mark.index] || null : null
    readonly property bool tight: width < 700
    property alias strip: strip
    implicitHeight: column.height + 20
    function write() { words.input.forceActiveFocus(); words.input.selectAll() }

    HoverHandler { id: over }
    readonly property alias hovered: over.hovered
    Glass { still: bench.player.film; look: bench.look; radius: Corner.free(Math.min(width, height)); clear: 0.4 }

    component Tool: GlassButton { look: bench.look; flat: true; width: 34 }
    component Gap: Item { width: 1; height: 32; Rectangle { x: 0; y: 7; width: 1; height: 18; color: bench.look.line } }

    Column {
        id: column
        anchors { left: parent.left; right: parent.right; top: parent.top; topMargin: 10 }
        spacing: 8
        Item {
            width: parent.width
            height: 32
            Row {
                x: 10
                spacing: bench.tight ? 0 : 3
                Tool { width: 40; Glyph { anchors.centerIn: parent; name: bench.player.playing ? "pause" : "play"; filled: true; size: 20; line: 1.6; color: bench.look.text } hint: bench.player.playing ? "Pause" : "Play"; onClicked: bench.theatre.run("toggle") }
                Gap {}
                Tool { glyph: "scissors"; hint: "Split Clip"; onClicked: bench.theatre.run("split") }
                Tool { glyph: "trash-2"; hint: "Delete"; enabled: bench.theatre.state.chosen; onClicked: bench.theatre.run("delete") }
                Tool { glyph: "plus"; hint: "Add Clip to End"; onClicked: bench.theatre.run("append") }
                Gap {}
                Tool { visible: bench.player.film; glyph: "rotate-cw"; hint: "Rotate Right"; onClicked: bench.theatre.run("rotate:90") }
                Tool { visible: bench.player.film; glyph: "square-split-horizontal"; hint: "Flip Horizontally"; onClicked: bench.theatre.run("flip:x") }
                Tool { visible: bench.player.film; glyph: "crop"; hint: "Crop"; onClicked: bench.theatre.run("crop") }
                Tool { visible: bench.player.film; glyph: "type"; hint: "Add Title"; onClicked: bench.theatre.run("title") }
                Tool { visible: bench.player.film; glyph: "eye-off"; hint: "Blur a Part"; onClicked: bench.theatre.run("hide") }
                Tool { id: sound; glyph: bench.film.silent ? "volume-x" : bench.film.sound ? "music" : "volume-2"; hint: "Sound"; onClicked: { const p = sound.mapToItem(null, 0, -6); bench.theatre.popup(bench.theatre.ofSound(), p.x, p.y, bench.theatre.run, true) } }
                Gap { visible: !bench.tight }
                Tool { visible: !bench.tight; glyph: "undo-2"; hint: "Undo " + bench.cutter.undoName; enabled: bench.cutter.canUndo; onClicked: bench.theatre.run("undo") }
                Tool { visible: !bench.tight; glyph: "redo-2"; hint: "Redo " + bench.cutter.redoName; enabled: bench.cutter.canRedo; onClicked: bench.theatre.run("redo") }
            }
            Row {
                anchors { right: parent.right; rightMargin: 12 }
                spacing: 8
                Text { visible: !bench.tight; anchors.verticalCenter: parent.verticalCenter; text: photon.clock(bench.player.at, 1) + " of " + photon.clock(bench.film.length || 0, 1); color: bench.look.quiet; font { family: bench.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
                GlassButton { visible: bench.cutter.unsaved; look: bench.look; flat: true; text: "Save…"; onClicked: bench.theatre.run("save") }
                GlassButton { look: bench.look; accent: true; text: "Done"; onClicked: bench.theatre.run("edit") }
            }
        }
        Strip { id: strip; width: parent.width; height: implicitHeight; look: bench.look; theatre: bench.theatre }

        Item {                            // what can be set on the one that is chosen
            width: parent.width
            height: 26
            readonly property real part: (width - 28 - 3 * 14 - (bench.tight ? 0 : 130)) / 4
            Row {
                id: ofClip
                x: 14
                visible: bench.piece !== null
                spacing: 14
                component Set: Dial { look: bench.look; width: ofClip.parent.part; lead: bench.tight ? 52 : 60; enabled: bench.piece !== null; onBegun: bench.cutter.hold(true); onEnded: bench.cutter.hold(false) }
                // Twice as fast is as far from normal as half as fast: the place is the logarithm of the ratio.
                Set { label: "Speed"; from: -2; to: 2; step: 0.25; value: bench.piece ? Math.log2(bench.piece.speed) : 0; shown: bench.piece ? Menus.ratio(bench.piece.speed) : ""; onMoved: v => bench.cutter.set(bench.cutter.chosen, "speed", Math.pow(2, Math.round(v * 8) / 8)) }
                Set { label: "Sound"; to: 2; first: 1; value: bench.piece ? bench.piece.volume : 1; shown: Math.round(value * 100) + " %"; onMoved: v => bench.cutter.set(bench.cutter.chosen, "volume", Math.round(v * 20) / 20) }
                Set { label: "Fade in"; to: 5; value: bench.piece ? bench.piece.fadeIn : 0; shown: value.toFixed(1) + " s"; onMoved: v => bench.cutter.set(bench.cutter.chosen, "fadeIn", Math.round(v * 10) / 10) }
                Set { label: "Fade out"; to: 5; value: bench.piece ? bench.piece.fadeOut : 0; shown: value.toFixed(1) + " s"; onMoved: v => bench.cutter.set(bench.cutter.chosen, "fadeOut", Math.round(v * 10) / 10) }
            }
            Row {
                x: 14
                visible: bench.title !== null
                spacing: 14
                V.Field { id: words; width: bench.tight ? 170 : 240; look: bench.look; text: bench.title ? bench.title.text : ""; input.onTextEdited: if (input.text.trim() !== "") bench.cutter.setTitle(bench.mark.index, { text: input.text }); onSubmitted: bench.theatre.forceActiveFocus() }
                Dial { look: bench.look; width: 170; lead: 40; anchors.verticalCenter: parent.verticalCenter; label: "Size"; from: 0.03; to: 0.3; first: 0.07; value: bench.title ? bench.title.size : 0.07; shown: Math.round(value * 100) + " %"; onBegun: bench.cutter.hold(true); onEnded: bench.cutter.hold(false); onMoved: v => bench.cutter.setTitle(bench.mark.index, { size: v }) }
                Swatches { visible: !bench.tight; anchors.verticalCenter: parent.verticalCenter; look: bench.look; chosen: bench.title ? bench.title.colour : ""; onPicked: c => bench.cutter.setTitle(bench.mark.index, { colour: c }) }
            }
            Text { x: 14; visible: bench.piece === null && bench.title === null; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 170; elide: Text.ElideRight; text: bench.patch ? "Put the frame over what nobody shall see." : "Choose a clip. Its yellow ends can be pulled."; color: bench.look.quiet; font { family: bench.look.font; pixelSize: 12 } }
            Row {                         // nearer
                visible: !bench.tight
                anchors { right: parent.right; rightMargin: 14; verticalCenter: parent.verticalCenter }
                spacing: 6
                Glyph { anchors.verticalCenter: parent.verticalCenter; name: "search"; size: 13; color: bench.look.quiet }
                V.Slide { width: 80; look: bench.look; name: "Zoom"; to: 1; value: Math.log2(strip.zoom) / Math.log2(bench.theatre.mostZoom); onMoved: v => strip.zoom = Math.pow(bench.theatre.mostZoom, v) }
            }
        }
    }
}
