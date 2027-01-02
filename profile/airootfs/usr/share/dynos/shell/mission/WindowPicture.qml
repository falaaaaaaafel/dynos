import QtQuick
import QtQuick.Window
import "../look"
import "../look/Corner.js" as Corner
import "../physics/Optics.js" as Optics

// A window at any size, as it looks on the desktop: what its app draws, with the round corner, the room around it, the bar
// that the compositor puts on top, and its shadow (look/window.frag). The app itself is shown as it comes, without a copy;
// only an app that fills its window to the corners goes through one, to be cut. So does one that draws its bar itself (`row`).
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
    property bool alone: true             // false: the window itself lies below it, with a shadow of its own
    readonly property bool loaded: !handle || inner.item !== null && inner.item.hasContent !== false // there is something to see
    function renew() { if (inner.item && inner.item.captureFrame) inner.item.captureFrame() }

    readonly property real part: width / Math.max(1, wide)
    readonly property bool own: (edge.side <= 0 || edge.row > 0) && !full // the app reaches into the corners

    Loader {
        id: inner
        x: shown.edge.side * shown.part
        y: shown.edge.top * shown.part
        z: 1
        width: shown.width - 2 * x
        height: shown.height - y - x
        sourceComponent: shown.picture
        onLoaded: item.handle = Qt.binding(() => shown.handle)
    }
    // Behind an app that is shown itself only its edge is needed, and a small copy has that. The size of a whole copy goes in
    // steps, so that it is not made anew for every picture of a movement.
    ShaderEffectSource {
        id: copy
        visible: false
        sourceItem: inner
        hideSource: shown.own
        textureSize: shown.own ? Qt.size(step(inner.width), step(inner.height)) : Qt.size(1024, 640)
        function step(length) { return Math.max(1, Math.ceil(length * Screen.devicePixelRatio / 256)) * 256 }
    }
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
        readonly property real itself: shown.own ? 0 : 1
        readonly property real drop: 9 * shown.part
        readonly property real soft: 9 * shown.part
        readonly property real shadow: shown.full || !shown.alone ? 0 : shown.active ? 0.44 : 0.3

        x: -air
        y: -air
        width: shown.width + 2 * air
        height: shown.height + 2 * air
        fragmentShader: Qt.resolvedUrl("../look/window.frag.qsb")
    }

    // The bar has its real size and is made smaller as a whole. One that the app draws has all but the lights.
    Item {
        z: 2
        visible: height > 0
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
            text: shown.title
            color: shown.active ? shown.look.text : shown.look.quiet
            font { family: shown.look.font; pixelSize: 15; weight: Font.DemiBold }
        }
    }
}
