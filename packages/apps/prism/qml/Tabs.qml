pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "Held.js" as Held

// The open documents, as wide as they find room, below the bar. Pages that are held over one bring it forward.
Item {
    id: tabs
    required property var look
    required property var space
    implicitHeight: 34
    readonly property real one: Math.min(220, (width - 16) / Math.max(1, space.tabs.count))
    Repeater {
        model: tabs.space.tabs
        Item {
            id: tab
            required property int index
            required property var folio
            readonly property bool here: tabs.space.tab === index
            x: place.value
            y: 2
            width: tabs.one - 4
            height: 28
            Accessible.role: Accessible.PageTab
            Accessible.name: folio.title
            Body { id: place; size: 60; goal: 10 + tab.index * tabs.one }
            Rectangle { anchors.fill: parent; radius: Corner.free(height); color: tab.here ? (tabs.look.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.09)) : over.hovered || air.containsDrag ? tabs.look.hover : "transparent" }
            Text {
                anchors { left: parent.left; right: parent.right; leftMargin: 26; rightMargin: 26; verticalCenter: parent.verticalCenter }
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: tab.folio.title
                color: tab.here ? tabs.look.text : tabs.look.quiet
                font { family: tabs.look.font; pixelSize: 12; weight: tab.here ? Font.DemiBold : Font.Normal }
            }
            HoverHandler { id: over }
            TapHandler { onTapped: tabs.space.tab = tab.index }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: tabs.space.closeTab(tab.index) }
            DropArea { id: air; anchors.fill: parent; keys: [Held.KIND]; Timer { interval: 450; running: air.containsDrag; onTriggered: tabs.space.tab = tab.index } onDropped: d => { tab.folio.insertFrom(Held.folio, Held.leaves, tab.folio.count, false); d.accept(Qt.CopyAction) } }
            Glyph {
                visible: over.hovered || tab.here
                anchors { left: parent.left; leftMargin: 8; verticalCenter: parent.verticalCenter }
                name: "x"
                size: 13
                line: 2.4
                color: tabs.look.quiet
                Accessible.role: Accessible.Button
                Accessible.name: "Close Tab"
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: tabs.space.closeTab(tab.index) }
            }
            Rectangle { visible: tab.folio.dirty; anchors { right: parent.right; rightMargin: 11; verticalCenter: parent.verticalCenter } width: 6; height: 6; radius: 3; color: tabs.look.quiet } // not saved yet
        }
    }
}
