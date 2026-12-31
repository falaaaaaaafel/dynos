import QtQuick
import "../../shell/look"

// A pane of glass over something that never changes, as the black below a film that is edited: it is drawn once, and then that
// picture is shown. The glass counts light for each of its points, which takes a weak graphics processor 8 ms for the bar of the
// editor; a finished picture takes next to nothing. Over what moves it would lag behind: there it is `Pane`.
Item {
    id: glass
    required property var look
    property real radius: height / 2
    property real clear: 0.5
    property bool still: true             // nothing behind it changes
    anchors.fill: parent

    Item {
        readonly property int room: 28    // for its shadow
        x: -room
        y: -room
        width: glass.width + 2 * room
        height: glass.height + 2 * room
        layer.enabled: glass.still && !glass.look.solid
        Pane { x: parent.room; y: parent.room; width: glass.width; height: glass.height; look: glass.look; radius: glass.radius; clear: glass.clear }
    }
}
