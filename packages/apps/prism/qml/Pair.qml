import QtQuick

// A name at the left and something to set at the right; above each other where there is no room.
Item {
    id: pair
    required property var look
    property string label: ""
    property real lead: 130
    default property alias content: inner.data
    readonly property bool tight: width < 340
    width: parent ? parent.width : 0
    implicitHeight: inner.childrenRect.height + (tight ? 20 : 0)
    Text { width: pair.tight ? pair.width : pair.lead - 10; y: pair.tight ? 0 : Math.max(0, (Math.min(32, inner.height) - height) / 2); textFormat: Text.PlainText; text: pair.label; elide: Text.ElideRight; color: pair.look.text; font { family: pair.look.font; pixelSize: 13 } }
    Item { id: inner; x: pair.tight ? 0 : pair.lead; y: pair.tight ? 20 : 0; width: pair.width - x; height: childrenRect.height }
}
