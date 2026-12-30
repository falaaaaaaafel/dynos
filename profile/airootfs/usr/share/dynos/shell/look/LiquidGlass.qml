import QtQuick
import QtQuick.Effects
import "../physics/Newton.js" as Newton
import "../physics/Optics.js" as Optics

// A pane of liquid glass over `behind`, an item it is not part of. Its shape is a drop's, its light is glass's, and
// it takes just as much colour as the text on it needs.
Item {
    id: glass
    required property var look
    required property Item behind
    property real radius: 14
    property real smoothness: 0.6         // 0: round corners, 1: squircles
    property real clear: 0.8              // 0..1
    property real gap: 5                  // how high it floats
    property real shine: 1
    property real shadow: 0.2
    property color body: look.dark ? "#17171a" : "#fbfbfd"
    property real contrast: 7             // of the text on it, at least
    readonly property real room: shadow > 0 ? 26 : 1
    readonly property var pane: Optics.paneOf(Math.min(width, height) / 2)

    function light(c) {
        const l = v => v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4)
        return 0.2126 * l(c.r) + 0.7152 * l(c.g) + 0.0722 * l(c.b)
    }
    function four(list, from) { return Qt.matrix4x4(...[0, 1, 2, 3].flatMap(r => [0, 1, 2, 3].map(c => list[from + c * 4 + r]))) }

    ShaderEffectSource {
        id: sharp
        anchors.fill: effect
        visible: false
        sourceItem: glass.behind
        sourceRect: { glass.x; glass.y; glass.width; glass.height; const p = glass.mapToItem(glass.behind, -glass.room, -glass.room); return Qt.rect(p.x, p.y, effect.width, effect.height) }
    }
    MultiEffect {
        id: blurred
        anchors.fill: effect
        source: sharp
        visible: false
        autoPaddingEnabled: false
        blurEnabled: true
        blurMax: 40
        blur: 0.7
    }
    ShaderEffectSource { id: softSource; anchors.fill: effect; visible: false; sourceItem: blurred; hideSource: false }

    ShaderEffect {
        id: effect
        x: -glass.room
        y: -glass.room
        width: glass.width + 2 * glass.room
        height: glass.height + 2 * glass.room
        readonly property var behind: sharp
        readonly property var soft: softSource
        readonly property real radius: glass.radius
        readonly property real power: 2 + 2.5 * Math.pow(glass.smoothness, 1.75)
        readonly property real reach: glass.pane.reach
        readonly property matrix4x4 slopeA: glass.four(glass.pane.slope, 0)
        readonly property matrix4x4 slopeB: glass.four(glass.pane.slope, 16)
        readonly property matrix4x4 riseA: glass.four(glass.pane.rise, 0)
        readonly property matrix4x4 riseB: glass.four(glass.pane.rise, 16)
        readonly property vector4d body: Qt.vector4d(glass.body.r, glass.body.g, glass.body.b, 0.9 - 0.75 * glass.clear)
        readonly property size size: Qt.size(width, height)
        readonly property real room: glass.room
        readonly property real gap: glass.gap
        readonly property real wide: 2 * Optics.capillary() * Math.sin(Optics.ANGLE / 2)
        readonly property real inkLight: glass.light(glass.look.text)
        readonly property real contrast: glass.contrast
        readonly property real shine: glass.shine
        readonly property real shadow: glass.shadow
        fragmentShader: Qt.resolvedUrl("glass.frag.qsb")
    }
}
