import QtQuick
import Quickshell

// Tells the compositor where a Pane is, so that it draws the glass there. The radius of the corners is given by leaving out
// that many pixels at both ends of the top row (packages/hyprland/dynos/Glass.hpp).
Region {
    id: area
    property Item pane
    property bool there: true
    property var follow: 0                // what else moves it: a transform. Its place and that of all around it are followed anyway
    readonly property var box: {
        if (!pane) return { x: 0, y: 0, width: 0, height: 0, radius: 0 }
        void [pane.width, pane.height, pane.radius, follow]
        for (let item = pane; item; item = item.parent) void [item.x, item.y, item.scale]
        const b = there && pane.visible ? pane.box() : null
        if (!b || b.width < 4 || b.height < 4) return { x: 0, y: 0, width: 0, height: 0, radius: 0 }
        b.radius = Math.min(b.radius, Math.floor((b.width - 1) / 2)) // a circle keeps a pixel of its top row
        return b
    }
    Region { x: area.box.x + area.box.radius; y: area.box.y; width: area.box.width - 2 * area.box.radius; height: area.box.height ? 1 : 0 }
    Region { x: area.box.x; y: area.box.y + 1; width: area.box.width; height: Math.max(0, area.box.height - 1) }
}
