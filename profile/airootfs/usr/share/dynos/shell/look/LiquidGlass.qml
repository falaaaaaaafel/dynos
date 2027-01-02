import QtQuick
import "../physics/Optics.js" as Optics
import "Corner.js" as Corner

// A pane of liquid glass inside a window, over a GlassGround. Its shape is a drop's, its light is glass's, and it takes
// just as much colour as the text on it needs. Panels and menus of the desktop get the same glass from the compositor.
Item {
    id: glass
    required property var look
    required property var ground
    property real radius: Corner.free(Math.min(width, height))
    property real power: Corner.powerOf(radius, Math.min(width, height)) // 2: round, more: squarer
    property real clear: 0.8              // 0..1
    property real bend: ground ? ground.bend : look.bend // 0..1: how much its edge bends what is behind it (liquidglass.glsl)
    property real shine: 1
    property real shadow: 0.2
    property color body: look.glassBody
    property real contrast: 7             // of the text on it, at least
    readonly property real bare: ground && Qt.colorEqual(body, look.glassBody) ? ground.bare : 0 // a colour that says something stays (an accent)
    readonly property real room: shadow > 0 ? 26 : 1
    readonly property real broad: Optics.wideOf(Math.min(radius, width / 2, height / 2) / Corner.reach(power))
    readonly property var drop: Optics.paneOf(Math.min(width, height) / 2, broad)

    function light(c) {
        const l = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * l(c.r) + 0.7152 * l(c.g) + 0.0722 * l(c.b)
    }
    function four(l, n) {                 // sixteen numbers as a matrix, column by column
        return Qt.matrix4x4(l[n], l[n + 4], l[n + 8], l[n + 12], l[n + 1], l[n + 5], l[n + 9], l[n + 13], l[n + 2], l[n + 6], l[n + 10], l[n + 14], l[n + 3], l[n + 7], l[n + 11], l[n + 15])
    }

    // Things move without telling those inside them, so where the pane is gets asked before each picture of the window.
    // No clock runs for it: a window at rest draws nothing.
    property point at: Qt.point(0, 0)
    function place() { const p = mapToItem(ground.of, 0, 0); if (p.x !== at.x || p.y !== at.y) at = Qt.point(p.x, p.y) }
    Connections { target: glass.counted ? glass.Window.window : null; function onAfterAnimating() { glass.place() } }

    // The picture behind is taken only while a pane is there to show it.
    property var counted: null
    readonly property var wanted: visible && ground ? ground : null
    function count() {
        if (counted === wanted) return
        if (counted) --counted.panes
        counted = wanted
        if (counted) { ++counted.panes; place() }
    }
    onWantedChanged: count()
    Component.onCompleted: count()
    Component.onDestruction: if (counted) --counted.panes

    ShaderEffect {
        id: effect
        x: -glass.room
        y: -glass.room
        width: glass.width + 2 * glass.room
        height: glass.height + 2 * glass.room
        readonly property var soft: glass.ground ? glass.ground.soft : null
        readonly property rect area: glass.ground ? glass.ground.area : Qt.rect(0, 0, 1, 1)
        readonly property vector4d part: Qt.vector4d((glass.at.x - glass.room - area.x) / area.width, (glass.at.y - glass.room - area.y) / area.height, width / area.width, height / area.height)
        readonly property real radius: Math.min(glass.radius, glass.width / 2, glass.height / 2)
        readonly property real power: glass.power
        readonly property real reach: glass.drop.reach
        readonly property matrix4x4 slopeA: glass.four(glass.drop.slope, 0)
        readonly property matrix4x4 slopeB: glass.four(glass.drop.slope, 16)
        readonly property matrix4x4 riseA: glass.four(glass.drop.rise, 0)
        readonly property matrix4x4 riseB: glass.four(glass.drop.rise, 16)
        readonly property vector4d body: Qt.vector4d(glass.body.r, glass.body.g, glass.body.b, (0.55 - 0.5 * glass.clear) * (1 - glass.bare))
        readonly property size size: Qt.size(width, height)
        readonly property real room: glass.room
        readonly property real gap: 5 + 23 * glass.bend
        readonly property real bend: glass.bend
        readonly property real broad: glass.broad
        readonly property real wide: 2 * Optics.capillary() * glass.broad * Math.sin(Optics.ANGLE / 2)
        readonly property real inkLight: glass.light(glass.look.text)
        readonly property real contrast: Math.pow(glass.contrast, 1 - glass.bare)
        readonly property real vivid: 1 + 0.25 * (glass.ground ? Math.min(1, glass.ground.blur / 0.25) : 1)
        readonly property real shine: glass.shine
        readonly property real shadow: glass.shadow
        fragmentShader: Qt.resolvedUrl("glass.frag.qsb")
    }
}
