pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Films on their way out. What is finished can be taken from here to anywhere.
Item {
    id: panel
    required property var look
    required property var theatre
    property var queue: photon.queue
    width: 360
    height: Math.min(380, column.height + 20)
    Pane { anchors.fill: parent; look: panel.look; radius: Corner.free(Math.min(width, height)); clear: 0.4 }
    Flickable {
        id: view
        anchors { fill: parent; margins: 10 }
        contentHeight: column.height
        clip: true
        Column {
            id: column
            width: view.width
            spacing: 6
            Item {
                width: parent.width
                height: 28
                Text { x: 6; anchors.verticalCenter: parent.verticalCenter; text: "Exports"; color: panel.look.text; font { family: panel.look.font; pixelSize: 13; weight: Font.DemiBold } }
                GlassButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } height: 28; look: panel.look; flat: true; text: "Clear"; visible: panel.queue.count > panel.queue.busy; onClicked: panel.queue.clear() }
            }
            Text { visible: panel.queue.count === 0; x: 6; bottomPadding: 6; text: "Nothing is on its way."; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 13 } }
            Repeater {
                model: panel.queue
                Item {
                    id: job
                    required property string name
                    required property string says
                    required property string jobState
                    required property double progress
                    required property double remaining
                    required property string path
                    required property string trouble
                    required property int jobId
                    required property double size
                    readonly property bool busy: jobState === "working" || jobState === "waiting" || jobState === "paused"
                    width: column.width
                    height: jobState === "failed" ? 40 + why.height : 48
                    Rectangle { anchors.fill: parent; radius: 10; color: over.hovered ? panel.look.hover : "transparent" }
                    HoverHandler { id: over; cursorShape: job.jobState === "done" ? Qt.OpenHandCursor : Qt.ArrowCursor }
                    Item {                // carried to another app
                        id: load
                        anchors.fill: parent
                        Drag.active: carry.active
                        Drag.dragType: Drag.Automatic
                        Drag.supportedActions: Qt.CopyAction
                        Drag.mimeData: ({ "text/uri-list": photon.url(job.path) })
                        DragHandler { id: carry; target: null; enabled: job.jobState === "done" }
                        TapHandler { enabled: job.jobState === "done"; onDoubleTapped: panel.theatre.openHere([job.path]) }
                    }
                    Text { id: title; anchors { left: parent.left; leftMargin: 8; right: keys.left; rightMargin: 6 } y: 6; textFormat: Text.PlainText; text: job.name; elide: Text.ElideMiddle; color: panel.look.text; font { family: panel.look.font; pixelSize: 13; weight: Font.Medium } }
                    Rectangle {
                        id: way
                        visible: job.busy
                        anchors { left: title.left; right: title.right }
                        y: 25
                        height: 4
                        radius: 2
                        color: panel.look.hover
                        Rectangle { width: Math.max(4, parent.width * job.progress); height: 4; radius: 2; color: job.jobState === "paused" ? panel.look.quiet : panel.look.accent }
                    }
                    Text {
                        id: why
                        anchors { left: title.left; right: title.right }
                        y: job.busy ? 32 : 24
                        wrapMode: job.jobState === "failed" ? Text.Wrap : Text.NoWrap
                        elide: job.jobState === "failed" ? Text.ElideNone : Text.ElideRight
                        textFormat: Text.PlainText
                        text: job.jobState === "failed" ? job.trouble : job.jobState === "done" ? photon.size(job.size) : job.jobState === "stopped" ? "Stopped" : job.jobState === "waiting" ? "Waiting" : job.jobState === "paused" ? "Paused" : job.says + (job.remaining >= 0 ? ", " + photon.clock(job.remaining) + " left" : "")
                        color: job.jobState === "failed" ? panel.look.red : panel.look.quiet
                        font { family: panel.look.font; pixelSize: 11; features: ({ tnum: 1 }) }
                    }
                    Row {
                        id: keys
                        anchors { right: parent.right; rightMargin: 2 }
                        y: 8
                        component Key: GlassButton { look: panel.look; flat: true; width: 30; height: 30 }
                        Key { visible: job.jobState === "working" || job.jobState === "paused"; glyph: job.jobState === "paused" ? "play" : "pause"; hint: job.jobState === "paused" ? "Go On" : "Pause"; onClicked: panel.queue.pause(job.jobId) }
                        Key { visible: job.jobState === "done"; glyph: "copy"; hint: "Copy File"; onClicked: { photon.copyFile(job.path); panel.theatre.say("Copied") } }
                        Key { visible: job.jobState === "done"; glyph: "folder-search"; hint: "Show in Vault"; onClicked: photon.show(job.path) }
                        Key { glyph: "x"; hint: job.busy ? "Stop" : "Remove from List"; onClicked: panel.queue.stop(job.jobId) }
                    }
                }
            }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
