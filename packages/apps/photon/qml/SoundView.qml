import QtQuick
import Dynos.Photon 1.0
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// A song: its picture if it has one, its name, and its sound as a curve that is also the way through it.
Item {
    id: view
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property alias cover: cover  // the picture is put here
    readonly property real side: Math.max(64, Math.min(150, height * 0.34))

    Rectangle {
        id: cover
        x: 28
        y: 8
        width: view.side
        height: view.side
        radius: Corner.free(height) / 2
        color: view.look.hover
        Glyph { visible: !view.player.cover; anchors.centerIn: parent; name: "music"; size: view.side * 0.38; line: 1.3; color: view.look.quiet }
    }
    Column {
        anchors { left: cover.right; leftMargin: 20; right: parent.right; rightMargin: 28; verticalCenter: cover.verticalCenter }
        spacing: 4
        Text { width: parent.width; textFormat: Text.PlainText; text: view.player.title; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight; color: view.look.text; font { family: view.look.font; pixelSize: 20; weight: Font.DemiBold } }
        Text { visible: text !== ""; width: parent.width; textFormat: Text.PlainText; text: view.player.artist; elide: Text.ElideRight; color: view.look.quiet; font { family: view.look.font; pixelSize: 14 } }
        Text { visible: view.theatre.loudness.ready; topPadding: 4; text: view.theatre.loudness.integrated.toFixed(1).replace("-", "−") + " LUFS, peak " + view.theatre.loudness.truePeak.toFixed(1).replace("-", "−") + " dBTP"; color: view.look.quiet; font { family: view.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
    }
    Scrubber {
        anchors { left: parent.left; right: parent.right; leftMargin: 28; rightMargin: 28; top: cover.bottom; topMargin: 26 }
        height: Math.max(40, Math.min(140, view.height - cover.y - cover.height - 40))
        tall: true
        shows: false
        look: view.look
        player: view.player
        loudness: view.theatre.loudness
    }
}
