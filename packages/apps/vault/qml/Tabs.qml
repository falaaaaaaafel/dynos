pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"

// The open tabs share one capsule below the bar; the one in front lies on it. At the right is what opens another.
Item {
    id: tabs
    required property var look
    required property var space
    readonly property real high: 28
    implicitHeight: high + 2 * Corner.RIM // its round end keeps the same way from the corner of the sheet all around

    function target(x, y) { const i = Math.floor((x - track.x) / one), page = space.pages.itemAt(i); return x >= track.x && y >= 0 && y < height && page && page.pane.list.folder ? { path: page.pane.list.folder, item: row.itemAt(i), name: page.pane.list.title } : null }
    readonly property real one: track.width / Math.max(1, space.tabs.count)
    Rectangle { id: track; x: Corner.RIM; y: Corner.RIM; width: parent.width - 3 * Corner.RIM - tabs.high; height: tabs.high; radius: Corner.capsule(height); color: tabs.look.dark ? Qt.rgba(1, 1, 1, 0.08) : Qt.rgba(0, 0, 0, 0.06) }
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
            y: Corner.RIM
            width: tabs.one
            height: tabs.high
            Body { id: place; size: 60; goal: track.x + tab.index * tabs.one }
            Rectangle { anchors { fill: parent; margins: 2 } radius: Corner.capsule(height); color: tab.here ? (tabs.look.dark ? Qt.rgba(1, 1, 1, 0.22) : "#ffffff") : over.hovered ? tabs.look.hover : "transparent"; border { width: tab.here && !tabs.look.dark ? 1 : 0; color: tabs.look.line } }
            Rectangle { visible: !tab.here && tab.index + 1 < tabs.space.tabs.count && tabs.space.tab !== tab.index + 1; anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 1; height: 14; color: tabs.look.line }
            Text {
                anchors { left: parent.left; right: parent.right; leftMargin: 28; rightMargin: 28; verticalCenter: parent.verticalCenter }
                horizontalAlignment: Text.AlignHCenter
                elide: Text.ElideMiddle
                textFormat: Text.PlainText
                text: tab.page ? tabs.space.title(tab.page.pane) : ""
                color: tab.here ? tabs.look.text : tabs.look.quiet
                font { family: tabs.look.font; pixelSize: 12; weight: tab.here ? Font.DemiBold : Font.Medium }
            }
            HoverHandler { id: over }
            TapHandler { onTapped: tabs.space.tab = tab.index }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: tabs.space.closeTab(tab.index) }
            Glyph {
                visible: over.hovered
                anchors { left: parent.left; leftMargin: 9; verticalCenter: parent.verticalCenter }
                name: "x"
                size: 12
                line: 2.6
                color: tabs.look.quiet
                Accessible.role: Accessible.Button
                Accessible.name: "Close Tab"
                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: tabs.space.closeTab(tab.index) }
            }
        }
    }
    GlassButton { anchors { right: parent.right; rightMargin: Corner.RIM } y: Corner.RIM; width: tabs.high; height: tabs.high; look: tabs.look; glyph: "plus"; hint: "New Tab"; onClicked: tabs.space.run("new-tab") }
}
