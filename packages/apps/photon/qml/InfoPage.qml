pragma ComponentBehavior: Bound
import QtQuick
import "../vault" as V

// What is known about the file, and how it is being played just now.
Column {
    id: page
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var loudness: theatre.loudness
    spacing: 14

    Component.onCompleted: player.inspecting = true
    Component.onDestruction: if (player) player.inspecting = false
    Connections { target: page.player; function onOpened() { page.player.inspecting = true } }

    Repeater {
        model: page.player.facts.concat(page.loudness.ready ? [{ title: "Loudness", rows: [["Integrated", page.loudness.integrated.toFixed(1).replace("-", "−") + " LUFS"], ["True peak", page.loudness.truePeak.toFixed(1).replace("-", "−") + " dBTP"]] }] : [])
        Column {
            id: part
            required property var modelData
            width: page.width
            spacing: 4
            Text { textFormat: Text.PlainText; text: part.modelData.title; bottomPadding: 1; color: page.look.text; font { family: page.look.font; pixelSize: 12; weight: Font.DemiBold } }
            Repeater { model: part.modelData.rows; V.Fact { required property var modelData; width: part.width; look: page.look; label: modelData[0]; value: modelData[1] } }
        }
    }
    Text { visible: page.loudness.path !== "" && !page.loudness.ready; width: page.width; wrapMode: Text.Wrap; text: "Measuring the sound: " + Math.round(page.loudness.progress * 100) + " %"; color: page.look.quiet; font { family: page.look.font; pixelSize: 12 } }
}
