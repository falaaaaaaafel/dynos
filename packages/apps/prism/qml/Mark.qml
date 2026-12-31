import QtQuick
import "../../shell/look"
import "Shapes.js" as Shapes

// The drawing of a tool: from the glyphs of dynOS, or one of Prism's own in the same manner.
Item {
    id: mark
    property string name: ""
    property color color: "#1d1d1f"
    property real size: 17
    property real line: 1.9
    width: size
    height: size
    Glyph { visible: Shapes.SHAPES[mark.name] === undefined; name: visible ? mark.name : ""; size: mark.size; line: mark.line; color: mark.color }
    Image { visible: Shapes.SHAPES[mark.name] !== undefined; width: mark.size; height: mark.size; sourceSize: Qt.size(Math.ceil(mark.size * 2), Math.ceil(mark.size * 2)); source: visible ? Shapes.uri(mark.name, mark.color, mark.line) : ""; opacity: mark.color.a }
}
