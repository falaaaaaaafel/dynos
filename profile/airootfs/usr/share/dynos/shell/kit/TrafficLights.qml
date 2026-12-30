import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton

// Close, minimize and zoom, for apps that draw their own title bar.
Row {
    id: lights
    property bool active: true            // the window has the keyboard
    property bool full: false
    signal close()
    signal minimize()
    signal zoom(bool full)                // full: the whole screen, else (with Option) as large as it fits

    spacing: 8
    readonly property bool lit: active || all.hovered
    HoverHandler { id: all }

    Repeater {
        model: [["#ff5f57", "x"], ["#febc2e", "minus"], ["#28c840", lights.full ? "minimize" : "maximize"]]
        Rectangle {
            id: light
            required property var modelData
            required property int index
            width: 13                     // the same as in dynos/titlebars.cpp and themes/dynOS: 21 from one to the next
            height: 13
            radius: 6.5
            color: lights.lit ? modelData[0] : Qt.rgba(0.5, 0.5, 0.52, 0.35)
            border { width: 0.5; color: Qt.rgba(0, 0, 0, 0.12) }
            scale: 1 + press.value
            Body { id: press; size: 24; material: Newton.RUBBER; fine: 0.002; goal: touch.pressed ? -0.14 : 0 }
            Glyph {
                anchors.centerIn: parent
                size: 8
                line: 3.6
                name: light.modelData[1]
                color: Qt.rgba(0, 0, 0, 0.55)
                visible: all.hovered
            }
            TapHandler {
                id: touch
                onTapped: point => light.index === 0 ? lights.close() : light.index === 1 ? lights.minimize() : lights.zoom(!(touch.point.modifiers & Qt.AltModifier))
            }
        }
    }
}
