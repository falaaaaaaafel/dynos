import QtQuick
import "../look"

// Small pictures of the apps of a group, two in a row, on the plate of its icon.
Item {
    id: group
    property var parts: []                // [{ source, plate }]
    property bool dark: false
    property int sharp: 64
    readonly property real cell: width * 0.31
    readonly property real gap: width * 0.02
    Repeater {
        model: group.parts
        AppIcon {
            required property var modelData
            required property int index
            readonly property int rows: Math.ceil(group.parts.length / 2)
            width: group.cell
            height: group.cell
            x: (group.width - 2 * group.cell - group.gap) / 2 + index % 2 * (group.cell + group.gap)
            y: (group.height - rows * group.cell - (rows - 1) * group.gap) / 2 + Math.floor(index / 2) * (group.cell + group.gap)
            source: modelData.source
            plate: modelData.plate
            dark: group.dark
            sharp: group.sharp
        }
    }
}
