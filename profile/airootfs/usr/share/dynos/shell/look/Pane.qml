import QtQuick
import "../physics/Optics.js" as Optics
import "Corner.js" as Corner

// A pane of glass that something lies on. In a panel of the desktop the compositor draws the glass, at the place that
// `box` tells (panels/GlassArea.qml), and this draws its shadow. Inside a window, or in a test picture, look.ground is what
// lies behind, and the glass is drawn here. With look.inlaid it lies on such a pane already. With look.solid there is no glass at all.
Item {
    id: pane
    required property var look
    property real radius: Corner.free(Math.min(width, height))
    property real power: Corner.powerOf(radius, Math.min(width, height))
    property real clear: 0.8
    property real contrast: 7
    property real shadow: look.dark ? 0.34 : 0.2
    property color body: look.glassBody
    property bool extra: false            // not the first on its panel: the compositor draws one pane for each
    readonly property real corner: Math.min(radius, width / 2, height / 2)
    readonly property bool inlaid: look.inlaid && !look.solid
    readonly property bool plain: look.solid || inlaid || extra && !look.ground
    readonly property bool byCompositor: !plain && !look.ground

    // Whole pixels of the panel, as the compositor wants them.
    function box() {
        const a = mapToItem(null, 0, 0), b = mapToItem(null, width, height)
        const x = Math.round(a.x), y = Math.round(a.y)
        const across = Math.round(b.x) - x, down = Math.round(b.y) - y
        return { x: x, y: y, width: across, height: down, radius: Math.min(Math.round(corner * (b.y - a.y) / Math.max(1, height)), Math.floor((across - 1) / 2)) } // some of its top row has to be left, also of a circle
    }

    Loader {
        anchors.fill: parent
        active: !pane.plain && !!pane.look.ground
        sourceComponent: LiquidGlass { look: pane.look; ground: pane.look.ground; radius: pane.corner; power: pane.power; clear: pane.clear; contrast: pane.contrast; body: pane.body; shadow: pane.shadow }
    }
    Rectangle {                           // the plain one: high contrast, or a computer that cannot do more
        anchors.fill: parent
        visible: pane.plain
        radius: pane.corner
        color: pane.look.solid ? pane.body : pane.inlaid && Qt.colorEqual(pane.body, pane.look.glassBody) ? pane.look.inlay : Qt.alpha(pane.body, 0.94)
        border { width: pane.inlaid ? 0 : 1; color: pane.look.line }
    }
    ShaderEffect {
        id: around
        visible: pane.shadow > 0 && (pane.byCompositor || pane.plain)
        x: -room
        y: -room
        width: pane.width + 2 * room
        height: pane.height + 2 * room
        readonly property real room: 34
        readonly property real radius: pane.corner
        readonly property real power: pane.power
        readonly property size size: Qt.size(width, height)
        readonly property real capillary: Optics.capillary()
        readonly property real drop: 5
        readonly property real soft: 5.5
        readonly property real shadow: pane.shadow
        fragmentShader: Qt.resolvedUrl("shade.frag.qsb")
    }
}
