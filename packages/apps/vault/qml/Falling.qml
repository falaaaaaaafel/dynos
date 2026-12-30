pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/physics/Newton.js" as Newton

// What is thrown away falls out of the window, as things do.
Item {
    id: air
    required property var look
    property string home: ""
    function drop(entry, x, y, size) { if (Newton.world.amount > 0 && children.length < 60) thing.createObject(air, { entry: entry, start: Qt.point(x, y), size: size }) }
    Component {
        id: thing
        FileIcon {
            id: one
            property point start
            property real t: 0
            // Each a little to the side and turning, but none twice as fast as another: drawn from its name, not by dice.
            readonly property real side: { let h = 7; for (const c of entry.name) h = (h * 31 + c.charCodeAt(0)) % 997; return h / 997 - 0.5 }
            readonly property var way: Newton.throwAt(side * 160, -Newton.jumpTo(size * 0.35), t)
            dark: air.look.dark
            home: air.home
            x: start.x + way.x
            y: start.y + way.y
            rotation: side * 220 * t
            FrameAnimation { running: true; onTriggered: { one.t += Math.min(frameTime, 0.05); if (one.y > air.height) one.destroy() } }
        }
    }
}
