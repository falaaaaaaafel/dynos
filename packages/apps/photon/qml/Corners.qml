import QtQuick
import QtQuick.Shapes

// Rounds what lies below it: it covers the four corners with the colour of the page.
Shape {
    id: corners
    property real radius: 8
    property color page
    preferredRendererType: Shape.CurveRenderer
    ShapePath {
        strokeColor: "transparent"
        fillColor: corners.page
        fillRule: ShapePath.OddEvenFill
        PathRectangle { x: -0.5; y: -0.5; width: corners.width + 1; height: corners.height + 1 }
        PathRectangle { width: corners.width; height: corners.height; radius: corners.radius }
    }
}
