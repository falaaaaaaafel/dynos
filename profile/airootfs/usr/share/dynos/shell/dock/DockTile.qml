import QtQuick
import "../look"

// What one thing in the Dock looks like. Where it is, how large and how flat, DockView works out.
Item {
    id: tile

    required property int index
    required property string key
    required property var dock

    readonly property var now: dock.info[key]
    property var info: ({})               // what it showed last, for as long as it takes to leave
    onNowChanged: if (now) info = now
    readonly property bool line: info.kind === "line"
    readonly property bool faint: dock.dims && info.kind === "app" && info.running === false && !info.always && dock.under !== key
    property var sim: null                // its state in the world of Newton (DockView.newSim)
    property real tall: 1                 // squash, its volume stays the same
    property real wide: 1

    Rectangle {                           // the separator
        visible: tile.line
        anchors.centerIn: parent
        width: tile.dock.upright ? tile.dock.base * 0.7 : 1
        height: tile.dock.upright ? 1 : tile.dock.base * 0.7
        color: tile.dock.look.line
    }

    AppIcon {
        id: picture
        visible: !tile.line
        anchors.fill: parent
        source: tile.info.source || ""
        plate: tile.info.plate !== false
        dark: tile.dock.look.dark
        sharp: tile.dock.sharp
        opacity: tile.sim && tile.sim.held ? 0 : tile.dock.pressed === tile.key ? 0.7 : tile.faint ? 0.62 : 1
        transform: Scale {
            origin.x: picture.width / 2
            origin.y: picture.height * 0.91
            xScale: tile.wide
            yScale: tile.tall
        }

        Parts { anchors.fill: parent; parts: tile.info.parts || []; dark: picture.dark; sharp: Math.max(64, picture.sharp / 2) } // of a group

        Rectangle {                       // a download, a copy, an update
            visible: tile.info.progress >= 0
            anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: parent.height * 0.16 }
            width: parent.width * 0.62
            height: Math.max(4, parent.height * 0.08)
            radius: height / 2
            color: Qt.rgba(0, 0, 0, 0.45)
            border { width: 1; color: Qt.rgba(1, 1, 1, 0.5) }
            Rectangle {
                x: 1.5
                y: 1.5
                height: parent.height - 3
                width: Math.max(height, (parent.width - 3) * Math.max(0, Math.min(1, tile.info.progress || 0)))
                radius: height / 2
                color: "#ffffff"
            }
        }

        Rectangle {                       // the badge
            visible: !!tile.info.badge
            anchors { right: parent.right; top: parent.top; margins: parent.width * 0.02 }
            height: Math.max(14, parent.width * 0.34)
            width: Math.max(height, count.implicitWidth + height * 0.6)
            radius: height / 2
            color: tile.dock.look.red
            Text {
                id: count
                anchors.centerIn: parent
                textFormat: Text.PlainText
                text: tile.info.badge || ""
                color: "white"
                font { family: tile.dock.look.font; pixelSize: parent.height * 0.66; weight: Font.Medium }
            }
        }
    }
}
