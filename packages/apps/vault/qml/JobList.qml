pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// What is being copied, converted and packed, how far it is, and the ways to hold or stop it.
Item {
    id: panel
    required property var look
    property var jobs: []
    width: 340
    height: Math.min(420, column.height + 24)
    Pane { anchors.fill: parent; look: panel.look; radius: Corner.free(Math.min(width, height)) }
    Flickable {
        id: view
        anchors { fill: parent; margins: 12 }
        contentHeight: column.height
        clip: true
        Column {
            id: column
            width: view.width
            spacing: 12
            Text { visible: panel.jobs.length === 0; text: "Everything is done"; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 13 } }
            Repeater {
                model: panel.jobs
                Item {
                    id: job
                    required property var modelData
                    width: column.width
                    height: 54
                    Text { id: title; anchors { left: parent.left; right: hold.left; rightMargin: 6 } textFormat: Text.PlainText; text: job.modelData.title; elide: Text.ElideMiddle; color: panel.look.text; font { family: panel.look.font; pixelSize: 13; weight: Font.Medium } }
                    Rectangle {
                        id: way
                        anchors { left: parent.left; right: hold.left; rightMargin: 8 }
                        y: 24
                        height: 4
                        radius: 2
                        color: panel.look.hover
                        Rectangle { visible: job.modelData.fraction >= 0; width: Math.max(4, parent.width * job.modelData.fraction); height: 4; radius: 2; color: job.modelData.paused ? panel.look.quiet : panel.look.accent }
                    }
                    Text { anchors { left: parent.left; right: hold.left } y: 34; textFormat: Text.PlainText; text: job.modelData.detail; elide: Text.ElideRight; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
                    GlassButton { id: hold; anchors { right: stop.left; verticalCenter: way.verticalCenter } width: 30; height: 30; look: panel.look; flat: true; glyph: job.modelData.paused ? "play" : "pause"; hint: job.modelData.paused ? "Go On" : "Pause"; onClicked: job.modelData.pause(!job.modelData.paused) }
                    GlassButton { id: stop; anchors { right: parent.right; verticalCenter: way.verticalCenter } width: 30; height: 30; look: panel.look; flat: true; glyph: "x"; hint: "Stop"; onClicked: job.modelData.stop() }
                }
            }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
