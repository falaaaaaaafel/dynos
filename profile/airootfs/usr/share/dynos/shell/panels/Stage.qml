import QtQuick
import Quickshell
import Quickshell.Wayland
import "../physics"

// The panel of something that opens and closes, a menu or the window with all apps. A new panel takes the computer a sixth of a second
// before its first picture, and the letters and icons of it as long again. So this one stays: while nothing is open it is a small
// empty square below everything, which costs nothing to show; it gets its size and comes to the front when it is needed.
PanelWindow {
    id: stage
    property bool open: false             // takes clicks and keys
    property bool there: false            // something of it is still to be seen
    property bool keys: open              // takes the keys
    property var area: null               // { x, y, width, height }: where it is on the screen
    property size middle                  // or how large it is, in the middle of the screen
    property rect takes: Qt.rect(0, 0, width, height) // the part of it that takes clicks
    readonly property bool up: open || there

    anchors { top: stage.area !== null; left: stage.area !== null }
    margins { left: stage.area ? stage.area.x : 0; top: stage.area ? stage.area.y : 0 }
    implicitWidth: !up ? 16 : area ? area.width : middle.width
    implicitHeight: !up ? 16 : area ? area.height : middle.height
    color: "transparent"
    Pulse {}
    exclusionMode: ExclusionMode.Ignore
    mask: Region { x: stage.takes.x; y: stage.takes.y; width: stage.open ? stage.takes.width : 0; height: stage.open ? stage.takes.height : 0 }
    WlrLayershell.layer: up ? WlrLayer.Overlay : WlrLayer.Background
    WlrLayershell.keyboardFocus: keys ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
}
