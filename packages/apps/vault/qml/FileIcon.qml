import QtQuick
import "../../shell/look/FileIcons.js" as Icons

// A file as a picture: a small view of what is in it, or else our drawing of its kind.
Item {
    id: icon
    property var entry: null
    property real size: 64
    property var look: null               // for light or dark, and the colour of folders
    readonly property bool dark: look ? look.dark : false
    property bool pale: false             // cut, and waits to be pasted
    property string home: ""
    readonly property bool shows: thumb.status === Image.Ready && thumb.implicitWidth > 1 // one that failed is empty
    readonly property real sharp: Math.max(1, Screen.devicePixelRatio)
    // In steps, so that a slider does not have every picture made again for each pixel.
    readonly property real wanted: size * sharp <= 128 ? 128 : size * sharp <= 256 ? 256 : 512

    implicitWidth: size
    implicitHeight: size
    opacity: pale ? 0.45 : entry && entry.hidden ? 0.6 : 1

    Image {
        anchors.fill: parent
        visible: !icon.shows
        sourceSize: Qt.size(Math.ceil(icon.size * icon.sharp), Math.ceil(icon.size * icon.sharp))
        source: icon.entry ? Icons.of(icon.entry, icon.size, icon.home, icon.dark, icon.look ? icon.look.accent : "") : ""
    }
    Image {
        id: thumb
        readonly property real inset: icon.size * 0.04
        anchors { fill: parent; margins: inset }
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        source: icon.entry && icon.size >= 28 ? icon.entry.picture || "" : ""
        sourceSize: Qt.size(icon.wanted, icon.wanted)
        Rectangle {                       // a white photo on a white window still has an edge
            anchors.centerIn: parent
            visible: icon.shows && icon.entry.group !== "app"
            width: thumb.paintedWidth
            height: thumb.paintedHeight
            color: "transparent"
            border { width: 1; color: icon.dark ? Qt.rgba(1, 1, 1, 0.22) : Qt.rgba(0, 0, 0, 0.18) }
        }
    }
    Rectangle {                           // a link says so
        visible: !!icon.entry && icon.entry.link === true
        width: Math.max(9, icon.size * 0.26)
        height: width
        radius: width / 2
        x: icon.size * 0.06
        y: icon.size - height - icon.size * 0.06
        color: "#ffffff"
        border { width: 1; color: Qt.rgba(0, 0, 0, 0.2) }
        Image { anchors { fill: parent; margins: parent.width * 0.18 } sourceSize: Qt.size(48, 48); source: Icons.url("<g transform='scale(5.33)' fill='none' stroke='" + (icon.entry && icon.entry.broken ? "#d93a3a" : "#40566e") + "' stroke-width='3' stroke-linecap='round' stroke-linejoin='round'><path d='M7 17 17 7M8 7h9v9'/></g>") }
    }
}
