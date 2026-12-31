import QtQuick
import "Held.js" as Held

// What hangs at the pointer while pages are dragged. Prism itself takes the pages; every other app gets a file with them.
Item {
    id: carry
    required property var space
    width: 1
    height: 1
    function lift(doc, leaves, item) {
        Held.take(doc.folio, leaves)
        item.grabToImage(r => {
            const url = carry.space.prism.dragged(doc.folio, leaves), data = { [Held.KIND]: "pages" }
            if (String(url)) data["text/uri-list"] = String(url)
            drag.Drag.mimeData = data
            drag.Drag.imageSource = r.url
            drag.Drag.hotSpot = Qt.point(item.width / 2, item.height / 2)
            drag.Drag.active = true
        }, Qt.size(item.width, item.height))
    }
    Item { id: drag; Drag.dragType: Drag.Automatic; Drag.supportedActions: Qt.CopyAction | Qt.MoveAction; Drag.proposedAction: Qt.MoveAction; Drag.onDragFinished: { drag.Drag.active = false; Held.drop() } }
}
