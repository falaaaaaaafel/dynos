pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../vault" as V
import "Menus.js" as Menus

// Subtitles: which, how they look, and when they come.
Column {
    id: page
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var words: player.lettering
    spacing: 8

    function late(v) { return (v > 0 ? "+" : v < 0 ? "−" : "") + Math.abs(v).toFixed(1) + " s" }
    V.Check { width: parent.width; look: page.look; text: "Show subtitles"; enabled: page.player.words.length > 0; on: page.words.shown; onToggled: on => page.player.setLettering("shown", on) }
    Choice { width: parent.width; look: page.look; label: "Track"; shown: { const t = page.player.words.find(t => t.on); return t ? t.name : page.player.words.length ? "Off" : "None Found" } onOpened: (x, y) => page.theatre.popup(Menus.words(page.theatre.state).filter(i => i.id !== "panel:words"), x, y, page.theatre.run) }
    Choice { width: parent.width; look: page.look; label: "Second"; enabled: page.player.words.length > 0; shown: { const t = page.player.words.find(t => t.id === page.player.word2); return t ? t.name : "Off" } onOpened: (x, y) => page.theatre.popup(Menus.seconds(page.theatre.state), x, y, page.theatre.run) }
    Item { width: 1; height: 2 }
    Dial { look: page.look; width: parent.width; label: "Size"; from: 0.5; to: 2; first: 1; value: page.words.size; shown: Math.round(value * 100) + " %"; onMoved: v => page.player.setLettering("size", Math.round(v * 20) / 20) }
    Dial { look: page.look; width: parent.width; label: "Height"; first: 0; value: 1 - page.words.place; shown: Math.round(value * 100) + " %"; onMoved: v => page.player.setLettering("place", 1 - Math.round(v * 50) / 50) }
    Dial { look: page.look; width: parent.width; label: "Time"; from: -10; to: 10; step: 0.1; value: page.words.delay; shown: page.late(value); onMoved: v => page.player.setLettering("delay", Math.round(v * 10) / 10) }
    Dial { visible: page.player.word2 > 0; look: page.look; width: parent.width; label: "Second"; from: -10; to: 10; step: 0.1; value: page.words.delay2; shown: page.late(value); onMoved: v => page.player.setLettering("delay2", Math.round(v * 10) / 10) }
    Item {
        width: parent.width
        height: 28
        Text { anchors.verticalCenter: parent.verticalCenter; text: "Colour"; color: page.look.text; font { family: page.look.font; pixelSize: 12 } }
        Swatches { x: 78; anchors.verticalCenter: parent.verticalCenter; look: page.look; chosen: page.words.colour; onPicked: c => page.player.setLettering("colour", c) }
    }
    V.Segments { width: parent.width; look: page.look; items: [{ id: "shadow", label: "Shadow" }, { id: "outline", label: "Outline" }, { id: "box", label: "Box" }]; chosen: page.words.back; onPicked: id => page.player.setLettering("back", id) }
    V.Check { width: parent.width; look: page.look; text: "Also for subtitles with their own look"; on: page.words.own; onToggled: on => page.player.setLettering("own", on) }
    GlassButton { x: -12; look: page.look; flat: true; glyph: "plus"; text: "Add Subtitles…"; onClicked: page.theatre.run("add-words") }
}
