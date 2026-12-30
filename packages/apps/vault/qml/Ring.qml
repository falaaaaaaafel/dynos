import QtQuick
import QtQuick.Shapes

// How far something is, as a ring; it turns while nobody knows.
Item {
    id: ring
    property color ink: "black"
    property real share: 0                // −1: nobody knows
    property real turn: 0
    NumberAnimation on turn { running: ring.visible && ring.share < 0; from: 0; to: 360; duration: 1100; loops: Animation.Infinite }
    Shape {
        anchors.fill: parent
        rotation: ring.share < 0 ? ring.turn : 0
        preferredRendererType: Shape.CurveRenderer
        ShapePath { strokeColor: Qt.alpha(ring.ink, 0.22); strokeWidth: 2.6; fillColor: "transparent"; PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.width / 2 - 1.3; radiusY: radiusX; sweepAngle: 360 } }
        ShapePath { strokeColor: ring.ink; strokeWidth: 2.6; fillColor: "transparent"; capStyle: ShapePath.RoundCap; PathAngleArc { centerX: ring.width / 2; centerY: ring.height / 2; radiusX: ring.width / 2 - 1.3; radiusY: radiusX; startAngle: -90; sweepAngle: 360 * (ring.share < 0 ? 0.25 : Math.max(0.02, ring.share)) } }
    }
}
