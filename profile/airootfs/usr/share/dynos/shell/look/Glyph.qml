import QtQuick
import "glyphs.js" as Glyphs

// A line icon: Glyph { name: "folder"; color: look.text }
Image {
    property string name: ""
    property color color: "#1d1d1f"
    property real line: 2                 // of 24
    property bool filled: false
    property real size: 16

    function hex(c) {
        const two = v => ("0" + Math.round(v * 255).toString(16)).slice(-2)
        return "%23" + two(c.r) + two(c.g) + two(c.b)
    }
    width: size
    height: size
    sourceSize: Qt.size(Math.ceil(size * 2), Math.ceil(size * 2))
    source: Glyphs.SHAPES[name] === undefined ? "" : "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 24 24' fill='"
        + (filled ? hex(color) : "none") + "' stroke='" + hex(color) + "' stroke-width='" + line + "' stroke-linecap='round' stroke-linejoin='round'>" + Glyphs.SHAPES[name] + "</svg>"
    opacity: color.a
}
