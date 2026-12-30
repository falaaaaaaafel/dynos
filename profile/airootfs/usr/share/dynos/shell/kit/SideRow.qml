import QtQuick
import "../look"

// A row of a sidebar: a small icon on a grey tile, and its name. The chosen one is blue.
Item {
    id: row
    required property var look
    property string glyph: ""
    property url picture: ""              // in place of the small icon: the icon of an app
    property bool plate: false
    property string text: ""
    property string count: ""
    property color tint: "transparent"    // a tag, for example, has its own colour
    property bool chosen: false
    property bool heading: false
    property int depth: 0
    default property alias more: tail.data // for example an eject button
    signal clicked(int button)

    implicitHeight: heading ? 26 : 30
    implicitWidth: 180

    Rectangle { anchors.fill: parent; radius: 8; visible: !row.heading; color: row.chosen ? row.look.accent : over.hovered ? row.look.hover : "transparent" }
    Rectangle {
        id: tile
        visible: !row.heading && row.glyph !== ""
        x: 7 + row.depth * 14
        anchors.verticalCenter: parent.verticalCenter
        width: 20
        height: 20
        radius: 5.5
        color: row.chosen ? Qt.rgba(1, 1, 1, 0.22) : row.look.hover
        Glyph { anchors.centerIn: parent; name: row.glyph; size: 13; line: 2.1; filled: row.tint.a > 0; color: row.tint.a > 0 ? row.tint : row.chosen ? "#ffffff" : row.look.text }
    }
    Loader {                              // only then: the apps of dynOS have no need of it
        active: String(row.picture) !== ""
        x: 6
        anchors.verticalCenter: parent.verticalCenter
        source: active ? "../look/AppIcon.qml" : ""
        onLoaded: { item.width = item.height = 24; item.sharp = 72; item.source = Qt.binding(() => row.picture); item.plate = Qt.binding(() => row.plate); item.dark = Qt.binding(() => row.look.dark) }
    }
    Text {
        anchors { left: parent.left; leftMargin: row.heading ? 8 : 34 + row.depth * 14; right: tail.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
        text: row.text
        elide: Text.ElideRight
        color: row.heading ? row.look.quiet : row.chosen ? "#ffffff" : row.look.text
        font { family: row.look.font; pixelSize: row.heading ? 11 : 13; weight: row.heading ? Font.DemiBold : Font.Normal }
    }
    Row {
        id: tail
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        Text { visible: text !== ""; text: row.count; color: row.chosen ? "#ffffff" : row.look.quiet; font { family: row.look.font; pixelSize: 11 } }
    }
    HoverHandler { id: over }
    TapHandler { enabled: !row.heading; acceptedButtons: Qt.LeftButton | Qt.RightButton; onTapped: (point, button) => row.clicked(button) }
}
