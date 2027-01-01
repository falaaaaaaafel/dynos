pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"

// The open tabs, as wide as they find room, below the bar.
Item {
    id: tabs
    required property var look
    required property var space
    implicitHeight: 28 + Corner.PLATE

    function target(x, y) { const i = Math.floor((x - Corner.PLATE) / one), page = space.pages.itemAt(i); return y >= 0 && y < height && page && page.pane.list.folder ? { path: page.pane.list.folder, item: row.itemAt(i), name: page.pane.list.title } : null }
    readonly property real one: Math.min(220, (width - 2 * Corner.PLATE + 4) / Math.max(1, space.tabs.count))
    Repeater {
        id: row
        model: tabs.space.tabs
        Item {
            id: tab
            required property int index
            readonly property var page: tabs.space.pages.count > index ? tabs.space.pages.itemAt(index) : null
            readonly property bool here: tabs.space.tab === index
            function receive(momentum) {}
            x: place.value
            y: Corner.PLATE
            width: tabs.one - 4
            height: 28
            Body { id: place; size: 60; goal: Corner.PLATE + tab.index * tabs.one }
            Rectangle { anchors.fill: parent; radius: Corner.free(height); color: tab.here ? (tabs.look.dark ? Qt.rgba(1, 1, 1, 0.16) : Qt.rgba(0, 0, 0, 0.09)) : over.hovered ? tabs.look.hover : "transparent" }
            Text {
                anchors { left: parent.left; right: parent.right; leftMargin: 26; rightMargin: 26; verticalCenter: parent.verticalCenter }
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                text: tab.page ? tab.page.pane.list.title : ""
                color: tab.here ? tabs.look.text : tabs.look.quiet
                font { family: tabs.look.font; pixelSize: 12; weight: tab.here ? Font.DemiBold : Font.Normal }
            }
            HoverHandler { id: over }
            TapHandler { onTapped: tabs.space.tab = tab.index }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: tabs.space.closeTab(tab.index) }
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
        }
    }
}
