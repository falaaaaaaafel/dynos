pragma ComponentBehavior: Bound
import QtQuick
import "../vault" as V
import "Menus.js" as Menus

// How it sounds: the equaliser, what is evened out, which speaker plays what, and when.
Column {
    id: page
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var sound: player.sound
    readonly property var now: theatre.loudness.ready && player.open ? theatre.loudness.level(player.at) : null
    spacing: 9

    function part(db) { return Math.max(0, Math.min(1, (db + 60) / 60)) } // −60 dBFS … 0 dBFS
    Item {                                // the signal of the file here, measured beforehand: RMS and true peak
        visible: page.now !== null
        width: parent.width
        height: 30
        Rectangle { id: scale; y: 4; width: parent.width; height: 6; radius: 3; color: page.look.hover }
        Rectangle { y: 4; width: page.now ? scale.width * page.part(page.now.rms) : 0; height: 6; radius: 3; color: page.look.text }
        Rectangle { y: 2; x: page.now ? Math.min(scale.width - 2, scale.width * page.part(page.now.peak)) : 0; width: 2; height: 10; radius: 1; color: page.now && page.now.peak > -1 ? page.look.red : page.look.text }
        Text { y: 15; text: page.now ? "RMS " + page.db(page.now.rms) : ""; color: page.look.quiet; font { family: page.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
        Text { y: 15; anchors.right: parent.right; text: page.now ? "Peak " + page.db(page.now.peak) : ""; color: page.look.quiet; font { family: page.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
    }
    function db(v) { return v < -99 ? "−∞ dBFS" : v.toFixed(1).replace("-", "−") + " dBFS" }

    Choice { visible: page.player.voices.length > 1; width: parent.width; look: page.look; label: "Track"; shown: { const t = page.player.voices.find(t => t.on); return t ? t.name : "None" } onOpened: (x, y) => page.theatre.popup(Menus.voices(page.theatre.state), x, y, page.theatre.run) }
    Choice { width: parent.width; look: page.look; label: "Equaliser"; shown: { const p = page.player.presets().find(p => p.id === page.sound.preset); return p ? p.name : "Own" } onOpened: (x, y) => page.theatre.popup(Menus.presets(page.theatre.state), x, y, page.theatre.run) }
    Row {
        id: bands
        width: parent.width
        Repeater {
            model: page.player.bandNames()
            Band {
                required property string modelData
                required property int index
                width: bands.width / 10
                look: page.look
                name: modelData
                value: page.sound.bands[index]
                onMoved: v => { const all = page.sound.bands.slice(); all[index] = v; page.player.setSound("bands", all) }
            }
        }
    }
    Choice { width: parent.width; look: page.look; label: "Channels"; shown: Menus.MIXES.find(m => m[0] === page.sound.mix)[1]; onOpened: (x, y) => page.theatre.popup(Menus.choice("mix", Menus.MIXES, page.sound.mix), x, y, page.theatre.run) }
    Dial { look: page.look; width: parent.width; label: "Delay"; from: -2; to: 2; step: 0.05; value: page.sound.delay; shown: (value > 0 ? "+" : value < 0 ? "−" : "") + Math.abs(value).toFixed(2) + " s"; onMoved: v => page.player.setSound("delay", Math.round(v * 20) / 20) }
    V.Check { width: parent.width; look: page.look; text: "Night mode: soft is louder, loud is softer"; on: page.sound.night; onToggled: on => page.player.setSound("night", on) }
    V.Check { width: parent.width; look: page.look; text: "Same loudness for all (−16 LUFS)"; on: page.sound.even; onToggled: on => page.player.setSound("even", on) }
    V.Check { width: parent.width; look: page.look; text: "Volume up to 200 %, with a limiter"; on: page.theatre.prefs.loud; onToggled: on => page.theatre.prefer({ loud: on }) }
}
