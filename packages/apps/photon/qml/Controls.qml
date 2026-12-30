pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Menus.js" as Menus
import "Signs.js" as Signs

// The pane of glass that floats above the film: sound at the left, what moves it in the middle, what else there is at the
// right, and time below. A narrow window shows less of it, the least important first.
Item {
    id: controls
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property alias hovered: over.hovered
    readonly property alias scrubbing: scrubber.held
    readonly property bool wide: width >= 460
    readonly property bool roomy: width >= 560
    implicitWidth: 640
    implicitHeight: 94

    function below(item, items) { const p = item.mapToItem(null, 0, -6); theatre.popup(items, p.x, p.y, theatre.run, true) }
    HoverHandler { id: over }
    Pane { anchors.fill: parent; look: controls.look; radius: Corner.free(controls.height); clear: 0.55 }

    component Key: GlassButton { look: controls.look; flat: true; height: 34; width: 34 }

    Row {                                 // how loud
        id: loud
        x: 12
        y: 10
        spacing: 2
        Key { glyph: controls.player.muted || controls.player.volume === 0 ? "volume-x" : controls.player.volume < 0.4 ? "volume-1" : "volume-2"; hint: controls.player.muted ? "Sound On" : "Mute"; onClicked: controls.theatre.run("mute") }
        V.Slide {
            visible: controls.wide
            width: controls.roomy ? 92 : 66
            anchors.verticalCenter: parent.verticalCenter
            look: controls.look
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
        spacing: controls.wide ? 6 : 0
        Key { glyph: "skip-back"; hint: controls.player.chapters.length ? "Previous Chapter" : "Previous"; width: 38; height: 38; enabled: controls.player.open; onClicked: controls.theatre.run(controls.player.chapters.length ? "last-chapter" : "last") }
        Item {
            width: 46
            height: 38
            Key { anchors.fill: parent; glyph: ""; hint: controls.player.playing ? "Pause" : "Play"; enabled: controls.player.open; onClicked: controls.theatre.run("toggle") }
            Glyph { visible: !waits.visible; anchors.centerIn: parent; anchors.horizontalCenterOffset: controls.player.playing ? 0 : 1; name: controls.player.playing ? "pause" : "play"; size: 26; line: 1.6; filled: true; color: controls.look.text }
            V.Ring { id: waits; visible: controls.player.waiting || controls.player.loading; anchors.centerIn: parent; width: 22; height: 22; ink: controls.look.text; share: -1 }
        }
        Key { glyph: "skip-forward"; hint: controls.player.chapters.length ? "Next Chapter" : "Next"; width: 38; height: 38; enabled: controls.player.chapters.length > 0 || controls.player.hasNext; onClicked: controls.theatre.run(controls.player.chapters.length ? "next-chapter" : "next") }
    }
    Row {                                 // what else there is
        anchors { right: parent.right; rightMargin: 12 }
        y: 10
        spacing: 0
        Key { id: speed; visible: controls.wide || controls.player.speed !== 1; width: implicitWidth; text: Menus.ratio(controls.player.speed); hint: "Speed"; enabled: controls.player.open; onClicked: controls.below(speed, Menus.speeds(controls.theatre.state)) }
        Key { id: words; visible: controls.roomy && controls.player.film; glyph: "captions"; hint: "Subtitles"; onClicked: controls.below(words, Menus.words(controls.theatre.state)) }
        Key { visible: controls.roomy && controls.player.film; glyph: "picture-in-picture-2"; hint: "Float on Top"; on: controls.theatre.floats; onClicked: controls.theatre.run("float") }
        Key { visible: controls.wide && controls.player.film; glyph: controls.theatre.full ? "minimize" : "maximize"; hint: controls.theatre.full ? "Leave Full Screen" : "Full Screen"; onClicked: controls.theatre.run("full") }
        Key { id: more; glyph: "ellipsis"; hint: "More"; onClicked: controls.below(more, Menus.short(controls.theatre.state)) }
    }
    Text {
        id: gone
        anchors { left: parent.left; leftMargin: 16; verticalCenter: scrubber.verticalCenter }
        width: Math.max(implicitWidth, 34)
        text: photon.clock(controls.player.at)
        color: controls.look.text
        font { family: controls.look.font; pixelSize: 11; features: ({ tnum: 1 }) }
    }
    Scrubber { id: scrubber; anchors { left: gone.right; leftMargin: 10; right: rest.left; rightMargin: 10; bottom: parent.bottom; bottomMargin: 12 } look: controls.look; player: controls.player; loudness: controls.theatre.loudness; curved: controls.theatre.prefs.curve && controls.player.film }
    Text {
        id: rest
        property bool whole: false        // a click changes between what is left and all of it
        anchors { right: parent.right; rightMargin: 16; verticalCenter: scrubber.verticalCenter }
        width: Math.max(implicitWidth, 38)
        horizontalAlignment: Text.AlignRight
        text: controls.player.length > 0 ? (whole ? photon.clock(controls.player.length) : "−" + photon.clock((controls.player.length - controls.player.at) / controls.player.speed)) : ""
        color: controls.look.quiet
        font: gone.font
        TapHandler { onTapped: rest.whole = !rest.whole }
    }
}
