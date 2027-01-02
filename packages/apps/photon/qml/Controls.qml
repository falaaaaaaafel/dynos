pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Menus.js" as Menus
import "Signs.js" as Signs

// The pane of glass that floats above the film, as small as on a Mac: sound at the left, what moves it in the middle, what else there is at the
// right, and time below. A narrow window shows less of it, the least important first.
Item {
    id: controls
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property alias hovered: over.hovered
    readonly property alias scrubbing: scrubber.held
    readonly property bool wide: width >= 370
    readonly property bool steps: player.chapters.length > 0 || player.list.length > 1 // there is another one to go to
    property bool winds: false            // faster than it should be, in either direction, until it is stopped
    implicitWidth: 384
    implicitHeight: 84

    function below(item, items) { const p = item.mapToItem(null, 0, -6); theatre.popup(items, p.x, p.y, theatre.run, true) }
    // Twice as fast at once, and again with each press.
    function wind(way) {
        if (!player.playing || (theatre.backwards() ? -1 : 1) !== way) theatre.run("shuttle:" + way)
        theatre.run("shuttle:" + way)
        winds = true
    }
    function skip(way, option) {
        if (!steps || option) return wind(way)
        const what = player.chapters.length ? "chapter" : ""
        theatre.run((way > 0 ? "next" : "last") + (what ? "-" + what : ""))
    }
    HoverHandler { id: over }
    Pane { anchors.fill: parent; look: controls.look; radius: Corner.free(controls.height); clear: 0.6 }

    component Key: GlassButton { look: controls.look; flat: true; height: 32; width: 32 }
    component Sign: Glyph { anchors.centerIn: parent; line: 1.2; filled: true; color: controls.look.text }

    Row {                                 // how loud
        x: 10
        y: 10
        Key { glyph: controls.player.muted || controls.player.volume === 0 ? "volume-x" : controls.player.volume < 0.4 ? "volume-1" : "volume-2"; hint: controls.player.muted ? "Sound On" : "Mute"; onClicked: controls.theatre.run("mute") }
        V.Slide {
            visible: controls.wide
            width: 68
            anchors.verticalCenter: parent.verticalCenter
            look: controls.look
            shade: controls.look.text
            name: "Volume"
            to: controls.theatre.prefs.loud ? 2 : 1
            value: controls.player.muted ? 0 : controls.player.volume
            onMoved: v => controls.player.volume = to > 1 && Math.abs(v - 1) < 0.04 ? 1 : v
            // Above 1 the sound is lifted, and a limiter keeps it from breaking.
            Rectangle { visible: parent.to > 1; x: 7 + (parent.width - 14) / 2 - 1; y: 15; width: 2; height: 4; radius: 1; color: controls.look.quiet }
        }
    }
    Row {                                 // what moves it
        anchors.horizontalCenter: parent.horizontalCenter
        y: 8
        Key { height: 36; enabled: controls.player.open; hint: !controls.steps ? "Rewind" : controls.player.chapters.length ? "Previous Chapter" : "Previous"; onClicked: m => controls.skip(-1, (m & Qt.AltModifier) !== 0); Sign { name: controls.steps ? "skip-back" : "rewind"; size: 20 } }
        Key {
            width: 44
            height: 36
            hint: controls.player.playing ? "Pause" : "Play"
            enabled: controls.player.open
            onClicked: { controls.theatre.run(controls.winds && controls.player.playing ? "shuttle:0" : "toggle"); controls.winds = false }
            Sign { visible: !waits.visible; anchors.horizontalCenterOffset: controls.player.playing ? 0 : 1; name: controls.player.playing ? "pause" : "play"; size: 26 }
            V.Ring { id: waits; visible: controls.player.waiting || controls.player.loading; anchors.centerIn: parent; width: 22; height: 22; ink: controls.look.text; share: -1 }
        }
        Key { height: 36; enabled: controls.player.open && (!controls.steps || controls.player.chapters.length > 0 || controls.player.hasNext); hint: !controls.steps ? "Fast Forward" : controls.player.chapters.length ? "Next Chapter" : "Next"; onClicked: m => controls.skip(1, (m & Qt.AltModifier) !== 0); Sign { name: controls.steps ? "skip-forward" : "fast-forward"; size: 20 } }
    }
    Row {                                 // what else there is
        anchors { right: parent.right; rightMargin: 10 }
        y: 10
        Key { visible: controls.player.film; glyph: "picture-in-picture-2"; hint: "Float on Top"; on: controls.theatre.floats; onClicked: controls.theatre.run("float") }
        Key { id: words; visible: controls.wide && controls.player.film; glyph: "captions"; hint: "Subtitles"; onClicked: controls.below(words, Menus.words(controls.theatre.state)) }
        Key { id: more; glyph: text ? "" : "chevrons-right"; text: controls.player.speed !== 1 ? Menus.ratio(controls.player.speed) : ""; width: Math.max(32, text ? implicitWidth - 12 : 0); hint: "Speed and More"; onClicked: controls.below(more, Menus.short(controls.theatre.state)) }
    }
    Text {
        id: gone
        anchors { left: parent.left; leftMargin: 16; verticalCenter: scrubber.verticalCenter }
        width: Math.max(implicitWidth, 34)
        text: photon.clock(controls.player.at)
        color: controls.look.text
        font { family: controls.look.font; pixelSize: 11; features: ({ tnum: 1 }) }
    }
    Scrubber { id: scrubber; anchors { left: gone.right; leftMargin: 8; right: rest.left; rightMargin: 8; bottom: parent.bottom; bottomMargin: 10 } look: controls.look; player: controls.player; loudness: controls.theatre.loudness; curved: controls.theatre.prefs.curve && controls.player.film }
    Text {
        id: rest
        property bool still: false        // a click changes between all of it and what is left
        anchors { right: parent.right; rightMargin: 16; verticalCenter: scrubber.verticalCenter }
        width: Math.max(implicitWidth, 34)
        horizontalAlignment: Text.AlignRight
        text: controls.player.length > 0 ? (!still ? photon.clock(controls.player.length) : "−" + photon.clock((controls.player.length - controls.player.at) / controls.player.speed)) : ""
        color: controls.look.text
        font: gone.font
        TapHandler { onTapped: rest.still = !rest.still }
    }
}
