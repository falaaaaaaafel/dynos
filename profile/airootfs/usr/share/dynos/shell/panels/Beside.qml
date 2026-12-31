import QtQuick
import Quickshell
import Quickshell.Wayland

// Takes the clicks beside something that is open, so nothing below gets them. Nothing ever moves on it: whatever moves on a panel
// makes the compositor draw all of that panel again, with the glass below it, and of a whole screen that is too much for 60 pictures
// a second. So what moves has a panel of its own, no larger than it needs (`hole`: where), and this lies around it.
PanelWindow {
    id: beside
    property rect hole
    signal clicked(int button, real x, real y) // on the screen

    anchors { top: true; bottom: true; left: true; right: true }
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.layer: WlrLayer.Overlay
    mask: Region {
        width: beside.width
        height: beside.height
        Region { x: beside.hole.x; y: beside.hole.y; width: beside.hole.width; height: beside.hole.height; intersection: Intersection.Subtract }
    }
    MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: m => beside.clicked(m.button, m.x, m.y) }
}
