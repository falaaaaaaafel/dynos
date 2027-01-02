import QtQuick

// What something is, and its value, in one line or as many as it takes.
Item {
    id: fact
    required property var look
    property string label: ""
    property string value: ""
    property bool lined: false            // the value at the right, and a line below
    implicitHeight: words.implicitHeight + (lined ? 9 : 0)
    Rectangle { visible: fact.lined; anchors.bottom: parent.bottom; width: parent.width; height: 1; color: fact.look.line }
    Text { id: name; width: 78; textFormat: Text.PlainText; text: fact.label; elide: Text.ElideRight; color: fact.look.quiet; font { family: fact.look.font; pixelSize: 12 } }
    TextEdit {                            // so it can be copied
        id: words
        anchors { left: name.right; leftMargin: 8; right: parent.right }
        readOnly: true
        horizontalAlignment: fact.lined ? TextEdit.AlignRight : TextEdit.AlignLeft
        selectByMouse: true
        wrapMode: TextEdit.WrapAtWordBoundaryOrAnywhere
        text: fact.value
        color: fact.look.text
        selectionColor: fact.look.accent
        font: name.font
    }
}
