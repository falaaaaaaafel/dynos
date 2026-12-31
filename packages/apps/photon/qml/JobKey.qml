import QtQuick
import "../../shell/kit"
import "../vault" as V

// In the bar while films are on their way out: how far they are, and the list of them.
GlassButton {
    id: key
    required property var theatre
    readonly property var queue: photon.queue
    visible: queue.count > 0
    hint: "Exports"
    glyph: queue.busy ? "" : "share"
    onClicked: theatre.showJobs()
    V.Ring { visible: key.queue.busy > 0; anchors.centerIn: parent; width: 16; height: 16; ink: key.look.text; share: key.queue.progress }
}
