import QtQuick
import "../../shell/kit"

// A moving picture, frame by frame.
Item {
    id: bar
    required property var look
    required property var space
    property var reel: null
    height: 44
    Rectangle { anchors.fill: parent; color: bar.look.dark ? "#1e1e20" : "#ffffff" }
    Rectangle { width: parent.width; height: 1; color: bar.look.line }
    Row {
        anchors.centerIn: parent
        spacing: 4
        GlassButton { width: 34; look: bar.look; flat: true; glyph: "skip-back"; hint: "Previous Frame"; onClicked: { bar.reel.playing = false; bar.reel.index = (bar.reel.index + bar.reel.count - 1) % bar.reel.count } }
        GlassButton { width: 34; look: bar.look; flat: true; glyph: bar.reel && bar.reel.playing ? "pause" : "play"; hint: bar.reel && bar.reel.playing ? "Pause" : "Play"; onClicked: bar.space.run("reel") }
        GlassButton { width: 34; look: bar.look; flat: true; glyph: "skip-forward"; hint: "Next Frame"; onClicked: { bar.reel.playing = false; bar.reel.index = (bar.reel.index + 1) % bar.reel.count } }
        Slide { anchors.verticalCenter: parent.verticalCenter; width: Math.max(60, Math.min(320, bar.width - 280)); look: bar.look; name: "Frame"; from: 0; to: bar.reel ? Math.max(1, bar.reel.count - 1) : 1; step: 1; value: bar.reel ? bar.reel.index : 0; onMoved: v => { bar.reel.playing = false; bar.reel.index = Math.round(v) } }
        Text { anchors.verticalCenter: parent.verticalCenter; width: 120; text: bar.reel ? (bar.reel.index + 1) + " of " + bar.reel.count + ", " + bar.reel.ms + " ms" : ""; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
    }
}
