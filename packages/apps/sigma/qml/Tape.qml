import QtQuick
import "../../shell/kit"

// What was worked out before. A tap brings the result back, with Option the whole sum.
Item {
    id: tape
    required property var look
    required property var view

    Text { visible: tape.view.history.length === 0; anchors.centerIn: parent; text: "No history yet"; color: tape.look.quiet; font { family: tape.look.font; pixelSize: 13 } }
    ListView {
        id: list
        anchors { fill: parent; bottomMargin: 36 }
        clip: true
        model: tape.view.history
        delegate: Item {
            id: row
            required property var modelData
            width: ListView.view.width
            height: 44
            Rectangle { anchors { fill: parent; margins: 1 } radius: 8; color: tape.look.hover; visible: over.hovered }
            Text { x: 8; y: 6; width: parent.width - 16; horizontalAlignment: Text.AlignRight; elide: Text.ElideLeft; textFormat: Text.PlainText; text: row.modelData.sum; color: tape.look.quiet; font { family: tape.look.font; pixelSize: 11 } }
            Text { x: 8; y: 21; width: parent.width - 16; horizontalAlignment: Text.AlignRight; elide: Text.ElideLeft; text: row.modelData.shown; color: tape.look.text; font { family: tape.look.font; pixelSize: 14; weight: Font.Medium } }
            HoverHandler { id: over }
            TapHandler { id: touch; onTapped: touch.point.modifiers & Qt.AltModifier ? tape.view.recall(row.modelData.sum) : tape.view.type(row.modelData.plain) }
        }
        Scroller { anchors.fill: parent; view: list }
    }
    GlassButton { anchors { bottom: parent.bottom; horizontalCenter: parent.horizontalCenter } flat: true; look: tape.look; text: "Clear"; enabled: tape.view.history.length > 0; onClicked: tape.view.history = [] }
}
