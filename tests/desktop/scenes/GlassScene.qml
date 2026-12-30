import QtQuick
import "../shell/look"
import "../shell/look/Corner.js" as Corner

// Liquid glass over what is hardest for it: a wallpaper, black and white bars, and small text.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 760
    property bool dark: false
    property string paper: "folds-morning"
    Look { id: theme; dark: scene.dark; ground: backdrop }
    GlassGround { id: backdrop; of: desk }

    Item {
        id: desk
        anchors.fill: parent
        Image { anchors.fill: parent; source: "../wallpapers/" + scene.paper + ".jpg"; fillMode: Image.PreserveAspectCrop; sourceSize.width: 2560 }
        Row { x: 470; y: 60; Repeater { model: 24; Rectangle { required property int index; width: 14; height: 230; color: index % 2 ? "white" : "black" } } }
        Rectangle { x: 850; y: 60; width: 380; height: 230; color: "white"
            Text { anchors.fill: parent; anchors.margins: 10; wrapMode: Text.Wrap; font { family: "Inter"; pixelSize: 13 } color: "black"
                text: "Nature and Nature's laws lay hid in night. ".repeat(20) } }
        Grid { x: 60; y: 330; columns: 12; Repeater { model: 48; Rectangle { required property int index; width: 24; height: 24; color: Qt.hsla((index * 7 % 48) / 48, 0.8, 0.55, 1) } } }
    }
    component Menu: LiquidGlass {
        look: theme; ground: backdrop; width: 220; height: 24 * 5 + 10; radius: Corner.around(Corner.free(24), 5)
        Column { x: 5; y: 5; width: parent.width - 10
            Repeater { model: ["Open", "Quick Look", "Convert to PNG", "Share", "Get Info"]
                Item { required property string modelData; required property int index; width: 210; height: 24
                    Rectangle { anchors.fill: parent; visible: parent.index === 1; radius: Corner.free(24); color: theme.accent }
                    Text { x: 10; anchors.verticalCenter: parent.verticalCenter; text: parent.modelData; color: parent.index === 1 ? "white" : theme.text; font { family: theme.font; pixelSize: 13 } } } } }
    }
    Menu { x: 60; y: 60 }
    Menu { x: 520; y: 110 }
    Menu { x: 930; y: 110 }
    Menu { x: 100; y: 350 }
    LiquidGlass { look: theme; ground: backdrop; x: 420; y: 380; width: 32; height: 32; radius: 16; Glyph { anchors.centerIn: parent; name: "chevron-left"; color: theme.text } }
    LiquidGlass { look: theme; ground: backdrop; x: 470; y: 380; width: 130; height: 32; radius: 16; Text { anchors.centerIn: parent; text: "Convert"; color: theme.text; font { family: theme.font; pixelSize: 13 } } }
    LiquidGlass { look: theme; ground: backdrop; x: 640; y: 350; width: 100; height: 100; radius: 50; clear: 1; contrast: 1 }
    LiquidGlass { look: theme; ground: backdrop; x: 780; y: 350; width: 420; height: 200; radius: Corner.free(200); Text { anchors.centerIn: parent; text: "A panel of 420 by 200"; color: theme.text; font { family: theme.font; pixelSize: 15 } } }
    LiquidGlass { look: theme; ground: backdrop; x: 240; y: 660; width: 800; height: 72; radius: Corner.around(12.5, 9)
        clear: 0.95; contrast: 1
        Row { anchors.centerIn: parent; spacing: 6; Repeater { model: 12; Rectangle { required property int index; width: 52; height: 52; radius: 12; color: Qt.hsla(index / 12, 0.7, 0.55, 1) } } } }
    function at(t) {}
}
