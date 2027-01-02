pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look/Corner.js" as Corner

// The disk as a bar: what stays, and where dynOS goes. As wide as they are large, but never too narrow to be seen.
Item {
    id: disk
    required property var look
    required property var size            // bytes → words
    property var parts: []                // [{ name, size, kind }]
    readonly property real gap: 3
    readonly property real least: 72
    // Those that would be too narrow get `least`, the others share what is left by their size.
    readonly property var widths: {
        const room = width - gap * Math.max(0, parts.length - 1), narrow = new Set()
        for (;;) {
            const left = room - narrow.size * least, sum = parts.reduce((all, p, i) => narrow.has(i) ? all : all + p.size, 0)
            const next = parts.findIndex((p, i) => !narrow.has(i) && p.size / sum * left < least)
            if (next < 0) return parts.map((p, i) => narrow.has(i) ? least : p.size / sum * left)
            narrow.add(next)
        }
    }
    implicitHeight: 62

    Row {
        spacing: disk.gap
        Repeater {
            model: disk.parts
            Item {
                id: part
                required property var modelData
                required property int index
                readonly property bool ours: modelData.kind === "dynos"
                width: disk.widths[index] || 0
                height: disk.height
                Rectangle {
                    anchors.fill: parent
                    radius: Corner.free(Math.min(width, height))
                    color: part.ours ? disk.look.accent : part.modelData.kind === "free" ? "transparent" : disk.look.dark ? Qt.rgba(1, 1, 1, part.modelData.kind === "macos" ? 0.2 : 0.11) : Qt.rgba(0, 0, 0, part.modelData.kind === "macos" ? 0.13 : 0.07)
                    border { width: part.modelData.kind === "free" ? 1 : 0; color: disk.look.quiet }
                }
                Column {
                    anchors { left: parent.left; right: parent.right; margins: 10; verticalCenter: parent.verticalCenter }
                    spacing: 1
                    Text { width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: part.modelData.name; color: part.ours ? "#ffffff" : disk.look.text; font { family: disk.look.font; pixelSize: 13; weight: Font.DemiBold } }
                    Text { width: parent.width; elide: Text.ElideRight; text: disk.size(part.modelData.size); color: part.ours ? "#ffffff" : disk.look.quiet; font { family: disk.look.font; pixelSize: 12 } }
                }
            }
        }
    }
}
