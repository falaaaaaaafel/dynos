pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Wayland

// The corners of the screen. A pointer that is pushed into one always ends in its last pixel, so that is all they need, and
// only corners that do something exist.
Variants {
    id: corners
    required property var desk
    readonly property var kept: desk.settings.kept
    model: ["TopLeft", "TopRight", "BottomLeft", "BottomRight"].filter(where => corners.kept["corner" + where])

    PanelWindow {
        id: corner
        required property string modelData
        screen: corners.desk.screen
        anchors { top: modelData.startsWith("Top"); bottom: !modelData.startsWith("Top"); left: modelData.endsWith("Left"); right: !modelData.endsWith("Left") }
        implicitWidth: 1
        implicitHeight: 1
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        WlrLayershell.namespace: "dynos-corner"
        WlrLayershell.layer: WlrLayer.Overlay
        HoverHandler { onHoveredChanged: if (hovered) { const run = corners.desk.act[corners.kept["corner" + corner.modelData]]; if (run) run() } }
    }
}
