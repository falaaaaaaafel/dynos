pragma ComponentBehavior: Bound
import QtQuick
import "../look"

// The menu bar: the logo and the menus of the app in front on the left, what goes on with the computer on the right. The
// middle belongs to DynoShell's island. There is no glass below it; its ink is chosen for the wallpaper.
Item {
    id: bar
    required property var look
    property bool bright: false           // the wallpaper below is bright
    property var menus: []                // [{ title, items }], the first is the app's own
    property int open: -1                 // −1 none, 0 the logo, 1… menus
    property int last: 0                  // the one that was open before
    property var status: []               // [{ id, glyph, text, picture, level, charging }]
    property string pressed: ""           // the id of a status whose panel is open
    readonly property color ink: bright ? "#1d1d1f" : "#ffffff"
    signal wanted(int which)
    signal chosen(string id, int button)

    implicitHeight: 30

    function placeOf(which) {             // where its menu hangs
        const t = which === 0 ? logo : titles.itemAt(which - 1)
        return t ? t.mapToItem(null, 0, bar.height) : Qt.point(0, bar.height)
    }
    function at(x, y) {                   // the menu whose name is there
        if (y < 0 || y > height) return -1
        for (let i = 0; i <= menus.length; ++i) {
            const t = i === 0 ? logo : titles.itemAt(i - 1), p = t.mapFromItem(null, x, 1)
            if (p.x >= 0 && p.x < t.width) return i
        }
        return -1
    }

    component Light: Rectangle { anchors { fill: parent; topMargin: 3; bottomMargin: 3 } radius: height / 2; color: Qt.alpha(bar.ink, 0.2) }

    Row {
        id: left
        x: 10
        height: parent.height
        Item {
            id: logo
            width: 34
            height: parent.height
            Light { visible: bar.open === 0 }
            Image {
                anchors.centerIn: parent
                width: 19
                height: 19
                sourceSize: Qt.size(76, 76)
                source: bar.bright ? "../look/logo-dark.svg" : "../look/logo.svg"
                Accessible.name: "dynOS menu"
            }
            TapHandler { gesturePolicy: TapHandler.WithinBounds; onPressedChanged: if (pressed) bar.wanted(0) }
        }
        Repeater {
            id: titles
            model: bar.menus
            Item {
                id: title
                required property var modelData
                required property int index
                width: words.implicitWidth + 20
                height: left.height
                Light { visible: bar.open === title.index + 1 }
                Text {
                    id: words
                    anchors.centerIn: parent
                    text: title.modelData.title
                    color: bar.ink
                    font { family: bar.look.font; pixelSize: 13; weight: title.index === 0 ? Font.Bold : Font.Medium }
                }
                TapHandler { onPressedChanged: if (pressed) bar.wanted(title.index + 1) }
            }
        }
    }

    Row {
        anchors { right: parent.right; rightMargin: 10 }
        height: parent.height
        Repeater {
            model: bar.status
            Item {
                id: one
                required property var modelData
                width: inside.implicitWidth + 16
                height: bar.height
                Light { visible: bar.pressed === one.modelData.id }
                Row {
                    id: inside
                    anchors.centerIn: parent
                    spacing: 5
                    Text { visible: text !== ""; anchors.verticalCenter: parent.verticalCenter; text: one.modelData.text || ""; color: bar.ink; font { family: bar.look.font; pixelSize: 13; weight: Font.Medium; features: ({ tnum: 1 }) } }
                    Glyph { visible: !!one.modelData.glyph; anchors.verticalCenter: parent.verticalCenter; name: one.modelData.glyph || ""; size: 17; line: 2.1; color: bar.ink }
                    Image { visible: !!one.modelData.picture; anchors.verticalCenter: parent.verticalCenter; width: 17; height: 17; sourceSize: Qt.size(34, 34); source: one.modelData.picture || "" }
                    Item {                // a battery, filled as far as it is
                        visible: one.modelData.level !== undefined
                        anchors.verticalCenter: parent.verticalCenter
                        width: 27
                        height: 13
                        Rectangle { width: 24; height: 13; radius: 4; color: "transparent"; border { width: 1; color: Qt.alpha(bar.ink, 0.5) } }
                        Rectangle { x: 25; y: 4; width: 1.6; height: 5; radius: 0.8; color: Qt.alpha(bar.ink, 0.5) }
                        Rectangle { x: 2; y: 2; width: Math.max(2, 20 * (one.modelData.level || 0)); height: 9; radius: 2.2; color: one.modelData.charging ? "#34c759" : one.modelData.level <= 0.2 ? bar.look.red : bar.ink }
                        Glyph { visible: one.modelData.charging === true; x: 6.5; y: 1; size: 11; name: "zap"; filled: true; color: bar.bright ? "#ffffff" : "#1d1d1f" }
                    }
                }
                TapHandler { acceptedButtons: Qt.LeftButton | Qt.RightButton; onTapped: (point, button) => bar.chosen(one.modelData.id, button) }
            }
        }
    }
}
