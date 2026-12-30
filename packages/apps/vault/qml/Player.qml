import QtQuick
import QtMultimedia
import "../../shell/kit"
import "../../shell/look"

// Sound and video, played in their place. Apart from the rest, for not every system has Qt's multimedia.
Item {
    id: player
    required property var look
    required property string url
    function clock(ms) { const s = Math.floor(ms / 1000); return Math.floor(s / 60) + ":" + ("0" + s % 60).slice(-2) }

    MediaPlayer { id: media; source: player.url; autoPlay: true; videoOutput: picture; audioOutput: AudioOutput {} }
    VideoOutput { id: picture; anchors.fill: parent }
    Pane {
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 14 }
        look: player.look
        width: Math.min(420, parent.width - 24)
        height: 40
        radius: height / 2
        GlassButton { id: play; x: 4; anchors.verticalCenter: parent.verticalCenter; look: player.look; flat: true; glyph: media.playing ? "pause" : "play"; hint: media.playing ? "Pause" : "Play"; onClicked: media.playing ? media.pause() : media.play() }
        Text { id: now; x: 44; width: 38; anchors.verticalCenter: parent.verticalCenter; text: player.clock(media.position); color: player.look.quiet; font { family: player.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
        Slide { anchors { left: now.right; right: all.left; rightMargin: 10; verticalCenter: parent.verticalCenter } look: player.look; name: "Position"; to: Math.max(1, media.duration); step: 5000; value: media.position; onMoved: v => media.position = v }
        Text { id: all; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } text: player.clock(media.duration); color: player.look.quiet; font: now.font }
    }
}
