import QtQuick
import "../../shell/kit"

// What a sheet holds. In a window that is too small for all of it, it scrolls, and the buttons below stay where they are.
Item {
    id: room
    required property var sheet
    property real spacing: 8
    default property alias content: column.data
    readonly property real around: 140    // the sheet's own margins, its title and its buttons
    width: parent.width
    height: Math.min(column.height, Math.max(60, sheet.height - around))
    Flickable {
        id: view
        anchors.fill: parent
        contentHeight: column.height
        interactive: contentHeight > height
        clip: interactive
        boundsBehavior: Flickable.StopAtBounds
        Column { id: column; width: view.width; spacing: room.spacing }
    }
    Scroller { anchors.fill: view; view: view }
}
