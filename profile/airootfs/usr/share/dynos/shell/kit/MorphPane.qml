import QtQuick
import "../look"
import "../look/Corner.js" as Corner
import "../physics"

// A pane of glass with what lies on it, that fades in on its way out of a point and goes back there (physics/Morph.qml). Lay it out as
// it is when it is open: its place, its size and its content never change on the way, only what is seen of them.
Item {
    id: thing
    required property var look
    property bool open: false
    property real corner: Corner.free(Math.min(width, height))
    property alias from: morph.from       // out of which it comes, seen from its upper left corner; its middle if nobody says
    property alias seed: morph.size       // how large the circle is
    property alias clear: pane.clear
    property alias contrast: pane.contrast
    property alias extra: pane.extra
    property alias pane: pane
    property alias morph: morph
    default property alias content: inner.data
    readonly property bool there: morph.there
    readonly property bool settled: morph.near

    // A point of the same parent, the pointer (Press.qml), or its middle if there is none.
    function outOfPoint(at) { from = Qt.binding(() => at ? Qt.point(at.x - thing.x, at.y - thing.y) : Qt.point(thing.width / 2, thing.height / 2)) }

    // A rectangle of the same parent, an icon or a button: out of its middle, as large as it is.
    function outOf(rect) {
        from = Qt.binding(() => rect && rect.width > 0 ? Qt.point(rect.x + rect.width / 2 - thing.x, rect.y + rect.height / 2 - thing.y) : Qt.point(thing.width / 2, thing.height / 2))
        seed = Math.max(24, Math.min(64, rect ? Math.min(rect.width, rect.height) : 0))
    }

    visible: there
    Morph { id: morph; open: thing.open; width: thing.width; height: thing.height; corner: thing.corner }
    Pane { id: pane; look: thing.look; x: morph.shape.x; y: morph.shape.y; width: morph.shape.width; height: morph.shape.height; radius: morph.shape.radius; opacity: morph.glass }
    Item { id: inner; width: thing.width; height: thing.height; opacity: morph.ink; transform: morph.lay }
}
