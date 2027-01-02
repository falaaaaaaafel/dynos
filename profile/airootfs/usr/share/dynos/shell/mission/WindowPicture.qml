import QtQuick
import QtQuick.Window
import "../look"
import "../look/Corner.js" as Corner
import "../physics/Optics.js" as Optics
import "Portrait.js" as Portrait

// A window at any size, as it looks on the desktop. The compositor makes a portrait of it, with all that belongs to it, and that is shown as it
// comes (Portrait.js). Where there is only what the app draws (another compositor, a test), the round corner, the room around it, the bar on top
// and the shadow are made here (look/window.frag); an app that fills its window to the corners, or draws its bar itself (`row`), is cut then.
Item {
    id: shown
    required property var look
    property Component picture            // draws what the app draws; it gets `handle`
    property var handle
    property real wide: 100               // how large the window is on the desktop
    property real high: 100
    property var edge: ({ side: 0, top: 0, bar: 0 }) // Compositor.qml, around()
    property string title: ""
    property bool active: false           // it had the keyboard
    property bool full: false             // it fills the screen, and has no corners
    property real chosen: 0               // 1: with a frame around it
    property real restX: 0                // where it rests, in the scene: there it lies on whole pixels
    property real restY: 0
    property real dots: Screen.devicePixelRatio // pixels in one of these lengths
    readonly property bool loaded: !handle || inner.item !== null && inner.item.hasContent !== false // there is something to see

    readonly property real part: width / Math.max(1, wide)
    readonly property size taken: inner.item && inner.item.sourceSize !== undefined ? inner.item.sourceSize : Qt.size(0, 0)
    readonly property bool whole: loaded && Portrait.is(taken.width, taken.height, wide, high, dots)
    readonly property var laid: whole ? Portrait.laid(taken.width, taken.height, restX, restY, part, dots) : { x: edge.side * part, y: edge.top * part, width: width - 2 * edge.side * part, height: height - (edge.side + edge.top) * part }
    readonly property bool own: !whole && (edge.side <= 0 || edge.row > 0) && !full // the app reaches into the corners

    Loader {
        id: inner
        x: shown.laid.x
        y: shown.laid.y
        z: 1
        width: shown.laid.width
        height: shown.laid.height
        sourceComponent: shown.picture
        onLoaded: item.handle = Qt.binding(() => shown.handle)
    }
    // Behind an app that is shown itself only its edge is needed, and a small copy has that. The size of a whole copy goes in
    // steps, so that it is not made anew for every picture of a movement.
    ShaderEffectSource {
        id: copy
        visible: false
        sourceItem: shown.whole ? null : inner
        hideSource: shown.own
        textureSize: shown.own ? Qt.size(step(inner.width), step(inner.height)) : Qt.size(1024, 640)
        function step(length) { return Math.max(1, Math.ceil(length * Screen.devicePixelRatio / 256)) * 256 }
    }
    // Of a portrait there is only the frame to be made, and that lies over its shadow.
    ShaderEffect {
        readonly property var source: copy
        readonly property real radius: shown.full ? 0 : Corner.ofWindow(Math.min(shown.wide, shown.high)) * shown.part
        readonly property real power: Corner.POWER
        readonly property real air: 56 * shown.part + 4
        readonly property size size: Qt.size(width, height)
        readonly property vector4d app: Qt.vector4d(inner.x, inner.y, Math.max(1, inner.width), Math.max(1, inner.height))
        readonly property real capillary: Optics.capillary() * shown.part
        readonly property real bar: shown.edge.bar * shown.part
        readonly property color paper: shown.look.paper
        readonly property real ring: 3 * shown.chosen
        readonly property color accent: shown.look.accent
        readonly property real itself: shown.whole ? 2 : shown.own ? 0 : 1
        readonly property real drop: 9 * shown.part
        readonly property real soft: 9 * shown.part
        readonly property real shadow: shown.full ? 0 : shown.active ? 0.44 : 0.3

        z: shown.whole ? 2 : 0
        visible: !shown.whole || shown.chosen > 0
        x: -air
        y: -air
        width: shown.width + 2 * air
        height: shown.height + 2 * air
        fragmentShader: Qt.resolvedUrl("../look/window.frag.qsb")
    }

    // The bar has its real size and is made smaller as a whole. One that the app draws has all but the lights.
    Item {
        z: 2
        visible: height > 0 && !shown.whole
        width: shown.wide
        height: shown.edge.bar || shown.edge.row || 0
        scale: shown.part
        transformOrigin: Item.TopLeft
        Row {
            x: Corner.SIDE
            anchors.verticalCenter: parent.verticalCenter
            spacing: Corner.GAP
            Repeater {
                model: ["#ff5f57", "#febc2e", "#28c840"]
                Rectangle { required property string modelData; width: Corner.LIGHT; height: width; radius: width / 2; color: shown.active ? modelData : Qt.rgba(0.5, 0.5, 0.52, 0.55) }
            }
        }
        Text {
            visible: shown.edge.bar > 0
            anchors.centerIn: parent
            width: Math.min(implicitWidth, parent.width - 2 * (2 * Corner.SIDE + Corner.LIGHTS))
            elide: Text.ElideRight
            textFormat: Text.PlainText
            text: shown.title
            color: shown.active ? shown.look.text : shown.look.quiet
            font { family: shown.look.font; pixelSize: 15; weight: Font.DemiBold }
        }
    }
}
