import QtQuick
import "../../shell/look/Corner.js" as Corner
import "Typing.js" as Typing

// The name of a file, with the dots of its tags; on demand a field to change it in. A long name loses its middle, for its
// end tells the kind.
Item {
    id: label
    property var look
    property string text: ""
    property var tags: []
    property real room: 100
    property bool line: false             // one line, from the left: in lists
    property bool picked: false
    property bool active: true
    property bool renaming: false
    property bool whole: false            // a folder: what comes after a dot is no ending
    property color ink: picked && active ? "#ffffff" : look ? look.text : "black"
    signal named(string name)             // empty: as it was

    readonly property real dots: tags.length ? tags.length * 5 + 9 : 0
    implicitWidth: renaming ? room : Math.min(room, words.implicitWidth + dots + 10)
    implicitHeight: line ? 20 : words.implicitHeight + 3

    FontMetrics { id: measure; font: words.font }
    Rectangle {
        anchors.fill: parent
        visible: label.picked && !label.line && !label.renaming
        radius: Corner.free(Math.min(height, 20))
        color: label.active ? label.look.accent : label.look.dark ? Qt.rgba(1, 1, 1, 0.2) : Qt.rgba(0, 0, 0, 0.13)
    }
    Row {
        x: label.line ? 0 : 5
        y: label.line ? (parent.height - height) / 2 : 4
        spacing: -4
        Repeater { model: label.tags; Rectangle { required property var modelData; width: 9; height: 9; radius: 4.5; color: modelData; border { width: 1; color: label.look.dark ? "#1e1e20" : "#ffffff" } } }
    }
    Text {
        id: words
        visible: !label.renaming
        x: label.dots + (label.line ? 0 : 5)
        y: label.line ? (parent.height - height) / 2 : 1
        width: Math.min(implicitWidth, label.room - label.dots - 10)
        textFormat: Text.PlainText
        text: { const w = label.room - label.dots - 10, one = measure.advanceWidth(label.text) <= w; return one ? label.text : measure.elidedText(label.text, Text.ElideMiddle, label.line ? w : w * 1.62) }
        color: label.ink
        horizontalAlignment: label.line ? Text.AlignLeft : Text.AlignHCenter
        wrapMode: label.line ? Text.NoWrap : Text.WrapAtWordBoundaryOrAnywhere
        maximumLineCount: label.line ? 1 : 2
        elide: Text.ElideRight
        font { family: label.look ? label.look.font : ""; pixelSize: label.line ? 13 : 12 }
    }
    Loader {
        anchors { fill: parent; topMargin: label.line ? 0 : -1 }
        active: label.renaming
        sourceComponent: Rectangle {
            color: label.look.dark ? "#2c2c2e" : "#ffffff"
            radius: Corner.free(height)
            border { width: 2; color: label.look.accent }
            Keys.onPressed: e => e.accepted = true // what the field does not know must not reach the files behind it
            TextInput {
                id: input
                property bool over: false
                function end(name) { if (!over) { over = true; label.named(name !== label.text ? name : "") } }
                anchors { fill: parent; leftMargin: 6; rightMargin: 6 }
                verticalAlignment: TextInput.AlignVCenter
                clip: true
                selectByMouse: true
                text: label.text
                color: label.look.text
                selectionColor: label.look.accent
                selectedTextColor: "#ffffff"
                font: words.font
                Component.onCompleted: { Typing.listen(input, input.Keys); forceActiveFocus(); const dot = label.whole ? 0 : text.lastIndexOf("."); if (dot > 0) select(0, dot); else selectAll() }
                Keys.onReturnPressed: end(text)
                Keys.onEnterPressed: end(text)
                Keys.onEscapePressed: end("")
                onActiveFocusChanged: if (!activeFocus) end(text)
            }
        }
    }
}
