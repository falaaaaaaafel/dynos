import QtQuick
import "../shell/look"

// Panes without text over the hardest backgrounds, for glass_test.py: each is 200 x 120, light ones above, dark ones below.
Item {
    id: scene
    implicitWidth: 1000
    implicitHeight: 300
    Item {
        id: desk
        anchors.fill: parent
        Rectangle { width: 250; height: 300; color: "black" }
        Rectangle { x: 250; width: 250; height: 300; color: "white" }
        Row { x: 500; Repeater { model: 18; Rectangle { required property int index; width: 14; height: 300; color: index % 2 ? "white" : "black" } } }
        Grid { x: 750; columns: 10; Repeater { model: 120; Rectangle { required property int index; width: 25; height: 25; color: Qt.hsla((index * 7 % 40) / 40, 1, 0.5, 1) } } }
    }
    GlassGround { id: backdrop; of: desk }
    Look { id: day }
    Look { id: night; dark: true }
    Repeater {
        model: 8
        LiquidGlass {
            required property int index
            look: index > 3 ? night : day
            ground: backdrop
            x: 25 + index % 4 * 250; y: index > 3 ? 165 : 15; width: 200; height: 120
            radius: 13; clear: 1
        }
    }
    function at(t) {}
}
