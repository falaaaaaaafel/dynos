pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import "../look/Corner.js" as Corner
import "Ground.js" as Ground

// A name on the wallpaper, dark or light, whatever can be read there: below a file, a disk or a pile. `note`: a line below it.
Item {
    id: label
    required property var ground
    property string text: ""
    property string note: ""
    property bool on: false               // chosen
    property point spot                   // where its cell comes to rest: the wallpaper there says which letters
    readonly property bool dark: fit.dark
    readonly property real wide: words.wide
    readonly property real high: words.high
    readonly property var fit: ground.letters(spot.x + (Ground.WIDE - words.wide) / 2, spot.y + y, words.wide, words.high)
    readonly property bool bare: !on && fit.veil <= 0
    x: 3
    y: Ground.ICON + 13
    width: Ground.WIDE - 6
    height: high

    component Words: Item {
        id: both
        property color ink
        readonly property real wide: Math.max(name.contentWidth, below.visible ? below.contentWidth : 0)
        readonly property real high: name.contentHeight + (below.visible ? below.contentHeight : 0)
        width: label.width
        Text {
            id: name
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            maximumLineCount: label.note ? 1 : 2
            elide: Text.ElideRight
            lineHeight: 0.95
            textFormat: Text.PlainText
            text: label.text
            color: both.ink
            font { family: label.ground.look.font; pixelSize: 12; weight: Font.Medium }
        }
        Text {
            id: below
            visible: label.note !== ""
            y: name.contentHeight
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            textFormat: Text.PlainText
            text: label.note
            color: both.ink
            font { family: label.ground.look.font; pixelSize: 11 }
        }
    }

    Rectangle {
        visible: label.on
        x: (label.width - width) / 2
        y: -1
        width: words.wide + 10
        height: words.high + 2
        radius: Corner.free(18)
        color: label.ground.look.accent
    }
    // A glow of the other shade around the letters, and where a bright line of the wallpaper crosses them as much of it as
    // they need there.
    Repeater {
        model: label.bare ? [[0, 1], [0, -0.5], [0.8, 0.3], [-0.8, 0.3]] : 0
        Words { required property var modelData; x: modelData[0]; y: modelData[1]; ink: label.dark ? Qt.rgba(1, 1, 1, 0.3) : Qt.rgba(0, 0, 0, 0.34) }
    }
    Loader {
        active: label.fit.veil > 0 && !label.on
        sourceComponent: Item {
            width: label.width
            height: label.high
            opacity: Math.min(1, label.fit.veil * 1.15)     // the blur below takes a little of it
            layer.enabled: true
            layer.effect: MultiEffect { blurEnabled: true; blurMax: 6; blur: 1 }
            Repeater {
                model: 12                               // the letters, 2.5 px thicker all around
                Words { required property int index; x: 2.5 * Math.cos(index * Math.PI / 6); y: 2.5 * Math.sin(index * Math.PI / 6); ink: label.dark ? "#ffffff" : "#000000" }
            }
        }
    }
    Words { id: words; ink: label.on ? "#ffffff" : label.dark ? "#101012" : "#ffffff" }
}
