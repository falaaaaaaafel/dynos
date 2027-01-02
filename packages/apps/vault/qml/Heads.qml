pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// The headings of a list: a click sorts by one, and again turns it round; the line between two of them can be dragged.
Rectangle {
    id: heads
    required property var look
    property var columns: []              // [{ id, width }] after the name
    property string sort: "name"
    property bool backwards: false
    readonly property var titles: ({ name: "Name", modified: "Date Modified", created: "Date Created", size: "Size", kind: "Kind", tags: "Tags", where: "Where" })
    signal sorted(string by)
    signal wide(string id, real width)
    signal menu(real x, real y)

    implicitHeight: 2 * Corner.LIGHT + 4   // one small line of words
    color: look.dark ? "#1e1e20" : "#ffffff"

    component Head: Item {
        id: head
        property string name
        property bool atRight: false
        height: heads.height
        readonly property bool on: heads.sort === name
        Row {
            anchors { verticalCenter: parent.verticalCenter; left: head.atRight ? undefined : parent.left; right: head.atRight ? parent.right : undefined; leftMargin: 8; rightMargin: 8 }
            spacing: 3
            layoutDirection: head.atRight ? Qt.RightToLeft : Qt.LeftToRight
            Text { width: Math.min(implicitWidth, head.width - 30); elide: Text.ElideRight; text: heads.titles[head.name]; color: head.on ? heads.look.text : heads.look.quiet; font { family: heads.look.font; pixelSize: 11; weight: head.on ? Font.DemiBold : Font.Medium } }
            Glyph { visible: head.on; anchors.verticalCenter: parent.verticalCenter; name: heads.backwards ? "chevron-down" : "chevron-up"; size: 11; line: 2.6; color: heads.look.quiet }
        }
        TapHandler { acceptedButtons: Qt.LeftButton; onTapped: heads.sorted(head.name) }
    }

    TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => { const at = heads.mapToItem(null, p.position.x, p.position.y); heads.menu(at.x, at.y) } }
    Head { x: Corner.PLATE + 16; name: "name"; width: cells.x - x }
    Row {
        id: cells
        anchors { right: parent.right; rightMargin: Corner.PLATE }
        Repeater {
            model: heads.columns.length      // not the columns themselves: the one that is dragged has to stay
            Head {
                id: one
                required property int index
                readonly property var column: heads.columns[index] || { id: "name", width: 0 }
                name: column.id
                atRight: name === "size"
                width: column.width
                Rectangle { x: 0; width: 1; height: 13; anchors.verticalCenter: parent.verticalCenter; color: heads.look.line }
                MouseArea {
                    x: -4
                    width: 9
                    height: parent.height
                    cursorShape: Qt.SplitHCursor
                    property real from
                    onPressed: m => from = mapToItem(heads, m.x, 0).x
                    onPositionChanged: m => { const at = mapToItem(heads, m.x, 0).x, w = Math.max(56, Math.min(400, one.column.width + from - at)); if (w !== one.column.width) { from = at; heads.wide(one.name, w) } }
                }
            }
        }
    }
    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: heads.look.line }
}
