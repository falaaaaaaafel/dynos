pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"

// Below the picture while it is cropped: shapes to choose from, and the way out.
Item {
    id: bar
    required property var look
    required property var theatre
    readonly property size natural: theatre.player.natural
    implicitWidth: row.implicitWidth + 24
    implicitHeight: 48
    Glass { look: bar.look; clear: 0.45 }
    Row {
        id: row
        anchors.centerIn: parent
        spacing: 2
        Repeater {
            model: [[0, "Free"], [16 / 9, "16:9"], [4 / 3, "4:3"], [1, "1:1"], [9 / 16, "9:16"], [2.39, "2.39:1"]]
            GlassButton { required property var modelData; required property int index; visible: bar.theatre.width > 520 || index < 4; look: bar.look; flat: true; text: modelData[1]; on: Math.abs(bar.theatre.shape - modelData[0]) < 0.001; onClicked: bar.theatre.shapeCrop(modelData[0]) }
        }
        Text { anchors.verticalCenter: parent.verticalCenter; leftPadding: 10; rightPadding: 10; text: Math.round(bar.theatre.cut.width * bar.natural.width) + " × " + Math.round(bar.theatre.cut.height * bar.natural.height); color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
        GlassButton { look: bar.look; flat: true; text: "Cancel"; onClicked: bar.theatre.endCrop(false) }
        GlassButton { look: bar.look; accent: true; text: "Crop"; onClicked: bar.theatre.endCrop(true) }
    }
}
