import QtQuick
import Quickshell

// Tells the compositor where a Pane is, so that it draws the glass there. The radius of the corners is given by leaving out
// that many pixels at both ends of the top row (packages/hyprland/dynos/Glass.hpp).
Region {
    id: area
    property Item pane
    property bool there: true
    property var follow: 0                // anything else that moves it, such as a transform
    readonly property var box: {
        void [pane.x, pane.y, pane.width, pane.height, pane.radius, follow]
        const b = there && pane.visible ? pane.box() : null
        return b && b.width > 2 * b.radius && b.height > 2 ? b : { x: 0, y: 0, width: 0, height: 0, radius: 0 }
    }
    Region { x: area.box.x + area.box.radius; y: area.box.y; width: area.box.width - 2 * area.box.radius; height: area.box.height ? 1 : 0 }
    Region { x: area.box.x; y: area.box.y + 1; width: area.box.width; height: Math.max(0, area.box.height - 1) }
}
