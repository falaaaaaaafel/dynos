import QtQuick
import "../look"

// A row of a sidebar: a small icon in the color of the system (`gray`: without), and its name. The chosen one is gray with bold words. In a list
// to choose from (`choice`), where there is nothing beside it that shows what was chosen, it is blue.
Item {
    id: row
    required property var look
    property string glyph: ""
    property url picture: ""              // in place of the small icon: the icon of an app
    property bool plate: false
    property string text: ""
    property string count: ""
    property color tint: "transparent"    // a tag, for example, has its own color
    property bool gray: false
    property bool chosen: false
    property bool heading: false
    property bool choice: false        // not `list`: in a handler it would hide an id of that name
    property int depth: 0
    default property alias more: tail.data // for example an eject button
    readonly property color ink: choice && chosen ? "#ffffff" : look.text // of what is written on it
    readonly property color faint: choice && chosen ? "#ffffff" : look.quiet
    signal clicked(int button)
    property int clickedWith: 0           // the modifiers that were held then
    property point clickedAt              // and where: a menu opens there

    implicitHeight: heading ? 22 : choice ? 30 : 32
    implicitWidth: 180

    Rectangle { anchors.fill: parent; radius: 8; visible: !row.heading; color: row.chosen ? (row.choice ? row.look.accent : row.look.chosen) : over.hovered && row.choice ? row.look.hover : "transparent" }
    Glyph {                               // a tag is a dot, and smaller than an icon
        readonly property bool dot: row.tint.a > 0
        visible: !row.heading && row.glyph !== ""
        x: 18 - size / 2 + row.depth * 14
        anchors.verticalCenter: parent.verticalCenter
        name: row.glyph
        size: dot ? 13 : 18
        line: 2
        filled: dot
        color: dot ? row.tint : row.choice ? row.ink : row.gray ? row.look.quiet : row.look.accent
    }
    Loader {                              // only then: the apps of dynOS have no need of it
        active: String(row.picture) !== ""
        x: 6
        anchors.verticalCenter: parent.verticalCenter
        source: active ? "../look/AppIcon.qml" : ""
        onLoaded: { item.width = item.height = 24; item.sharp = 72; item.source = Qt.binding(() => row.picture); item.plate = Qt.binding(() => row.plate); item.dark = Qt.binding(() => row.look.dark) }
    }
    Text {
        anchors { left: parent.left; leftMargin: row.heading ? 7 : 36 + row.depth * 14; right: tail.left; rightMargin: 4; verticalCenter: parent.verticalCenter }
        textFormat: Text.PlainText
        text: row.text
        elide: Text.ElideRight
        color: row.heading ? row.look.quiet : row.ink
        font { family: row.look.font; pixelSize: row.heading ? 11 : 13; weight: row.heading || row.chosen && !row.choice ? Font.DemiBold : Font.Normal }
    }
    Row {
        id: tail
        anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter }
        Text { visible: text !== ""; textFormat: Text.PlainText; text: row.count; color: row.faint; font { family: row.look.font; pixelSize: 11 } }
    }
    HoverHandler { id: over }
    TapHandler { id: touch; enabled: !row.heading; acceptedButtons: Qt.LeftButton | Qt.RightButton; onTapped: (p, button) => { row.clickedWith = touch.point.modifiers; row.clickedAt = p.position; row.clicked(button) } }
}
