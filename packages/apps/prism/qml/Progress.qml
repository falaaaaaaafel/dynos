pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// What takes a while: how far it is, and a way to stop it. It comes only when it is not over at once.
Column {
    id: column
    required property var look
    property var works: []
    property bool more: false             // files are being opened
    spacing: 8
    component Line: Item {
        id: line
        property var work: null
        property string title: work ? work.title : ""
        property bool on: work !== null && work.running
        property bool late: false
        width: 300
        height: 44
        visible: on && late
        onOnChanged: late = false
        Timer { interval: 350; running: line.on; onTriggered: line.late = true }
        Pane { anchors.fill: parent; look: column.look; radius: Corner.free(height); clear: 0.4 }
        Text { x: 14; y: 7; width: parent.width - 62; elide: Text.ElideRight; textFormat: Text.PlainText; text: line.title; color: column.look.text; font { family: column.look.font; pixelSize: 12; weight: Font.Medium } }
        Rectangle { x: 14; y: 29; width: parent.width - 62; height: 4; radius: 2; color: column.look.hover; Rectangle { height: 4; radius: 2; width: Math.max(4, parent.width * (line.work ? line.work.progress : 0)); color: column.look.accent } }
        GlassButton { visible: line.work !== null; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } width: 30; height: 30; look: column.look; flat: true; glyph: "x"; hint: "Stop"; onClicked: line.work.stop() }
    }
    Repeater { model: column.works; Line { required property var modelData; work: modelData } }
    Line { title: "Opening"; on: column.more }
}
