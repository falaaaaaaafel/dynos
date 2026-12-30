pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// One of a few, side by side; the light slides to the one that is chosen.
Item {
    id: segments
    required property var look
    property var items: []                // [{ id, label, off }]
    property string chosen: ""
    signal picked(string id)

    readonly property int at: items.findIndex(i => i.id === chosen)
    implicitHeight: 28
    implicitWidth: items.length * 76
    Rectangle { anchors.fill: parent; radius: Corner.free(height); color: segments.look.dark ? Qt.rgba(1, 1, 1, 0.09) : Qt.rgba(0, 0, 0, 0.06) }
    Body { id: where; size: 30; goal: Math.max(0, segments.at) * segments.width / Math.max(1, segments.items.length) }
    Rectangle {
        visible: segments.at >= 0
        x: where.value + 2
        y: 2
        width: segments.width / Math.max(1, segments.items.length) - 4
        height: parent.height - 4
        radius: Corner.inside(Corner.free(parent.height), 2)
        color: segments.look.dark ? "#636366" : "#ffffff"
        border { width: 1; color: segments.look.line }
    }
    Row {
        Repeater {
            model: segments.items
            Item {
                id: one
                required property var modelData
                width: segments.width / segments.items.length
                height: segments.height
                opacity: modelData.off ? 0.4 : 1
                activeFocusOnTab: !modelData.off
                Accessible.role: Accessible.RadioButton
                Accessible.name: modelData.label
                Keys.onSpacePressed: segments.picked(modelData.id)
                Rectangle { anchors { fill: parent; margins: 2 } visible: one.activeFocus; radius: Corner.free(height); color: "transparent"; border { width: 2; color: segments.look.accent } }
                Text { anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 8); elide: Text.ElideRight; text: one.modelData.label; color: segments.look.text; font { family: segments.look.font; pixelSize: 12; weight: segments.chosen === one.modelData.id ? Font.DemiBold : Font.Normal } }
                TapHandler { enabled: !one.modelData.off; onTapped: segments.picked(one.modelData.id) }
            }
        }
    }
}
