pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Hyprland
import Quickshell.Wayland
import "CornerArm.js" as Arm

// The corners of the screen. A pointer that is pushed into one always ends in its last pixel, so that is all they need, and
// only corners that do something exist. While an app fills the screen none does (CornerArm.js).
Variants {
    id: corners
    required property var desk
    readonly property var kept: desk.settings.kept
    readonly property bool free: Arm.open(desk.compositor.windows, desk.compositor.desktop ? desk.compositor.desktop.id : 0, kept.cornersInFullScreen)
    property real laid: 0                 // when a layer last went away, or a window was let go of at the edge
    model: free ? ["TopLeft", "TopRight", "BottomLeft", "BottomRight"].filter(where => corners.kept["corner" + where]) : []

    property Connections layers: Connections {
        target: Hyprland
        enabled: corners.model.length > 0
        function onRawEvent(event) { if (event.name === "closelayer" || event.name === "dynos" && event.data.startsWith("placed,")) corners.laid = Date.now() }
    }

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
        HoverHandler { id: hand; onHoveredChanged: if (hovered) { dwell.came = Date.now(); dwell.restart() } else dwell.stop() }
        Timer {
            id: dwell
            property real came: 0
            interval: Arm.DWELL
            onTriggered: { const run = corners.desk.act[corners.kept["corner" + corner.modelData]]; if (run && Arm.acts(hand.hovered, corners.free, came, corners.laid)) run() }
        }
    }
}
