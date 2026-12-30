import QtQuick
import QtQuick.Window
import "EdgeFade.js" as EdgeFade

// The one edge of dynOS where something goes on out of sight: it loses its sharpness and its light, more and more towards the
// edge (edge.frag, EdgeFade.js). Every list, menu and bar uses it, through ScrollEdgeMask or the Scroller of the apps; nothing
// paints a fade of its own (tests/desktop/edge_test.py).
//
// As `layer.effect` it gets the picture of the view from there. Or give it a `source` and a `paper`, and it covers the place
// it lies on, as the bar of a window does with the page below it.
Item {
    id: edge

    property var source
    property bool horizontal: false
    property real start: 0                // the lengths of the two edges now
    property real end: 0
    property real full: 1                 // the length of a whole one
    property real frost: EdgeFade.FROST
    property color paper: "transparent"

    component Pass: ShaderEffect {
        readonly property real start: edge.start
        readonly property real end: edge.end
        readonly property real full: Math.max(1, edge.full)
        readonly property real spread: EdgeFade.spread(full)
        readonly property real dim: EdgeFade.DIM
        readonly property real frost: edge.frost
        readonly property real sideways: edge.horizontal ? 1 : 0
        property real last: 0
        readonly property real dots: Screen.devicePixelRatio
        readonly property size size: Qt.size(Math.max(1, width), Math.max(1, height))
        readonly property color paper: edge.paper

        width: edge.width
        height: edge.height
        fragmentShader: Qt.resolvedUrl("edge.frag.qsb")
    }

    Pass {
        id: across

        property var source: edge.source

        visible: false
        layer.enabled: true
        layer.smooth: true
    }

    Pass {
        property var source: across

        last: 1
    }
}
