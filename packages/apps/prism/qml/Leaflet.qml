import QtQuick
import Prism
import "../../shell/look"

// A page or a picture, small: in the side bar and on the contact sheet. It is chosen, dragged and turned there.
Item {
    id: small
    required property var look
    required property var doc
    required property int index
    required property double leaf
    required property double rev
    required property double wide
    required property double high
    required property string label
    required property string name
    required property bool changed
    required property int marks
    required property bool moving
    property real room: 120               // the square it has to fit into
    property bool tight: false            // no higher than it needs to be
    readonly property real tall: tight ? paper.height : room
    implicitHeight: tall + 42
    property bool picked: false
    readonly property var folio: doc ? doc.folio : null // the window may be going while the list is still there
    readonly property bool paged: folio !== null && folio.kind === "pdf"
    readonly property bool now: folio !== null && folio.current === index
    readonly property real k: Math.min(room / Math.max(1, wide), room / Math.max(1, high), paged ? 10 : Math.max(1, 24 / Math.max(wide, high)))
    readonly property Item paper: paper
    signal pressed(int modifiers)
    signal opened()
    signal menued(real x, real y)
    signal lifted()

    Accessible.role: Accessible.ListItem
    Accessible.name: (paged ? "Page " + label : name) + (marks ? ", with annotations" : "")
    // One card below the picture and its number: gray where one is, blue for what is chosen to be moved or turned.
    Rectangle { anchors { fill: paper; margins: -8; bottomMargin: -26 } radius: 10; color: small.picked ? Qt.alpha(small.look.accent, 0.32) : small.now ? small.look.chosen : "transparent" }
    Item {
        id: paper
        width: Math.max(8, Math.round(small.wide * small.k))
        height: Math.max(8, Math.round(small.high * small.k))
        x: (small.width - width) / 2
        y: 10 + (small.tall - height) / 2
        Rectangle { anchors.fill: parent; color: "#ffffff"; visible: small.paged || !sheet.ready; opacity: small.paged ? 1 : 0.08 }
        SheetItem { id: sheet; anchors.fill: parent; small: true; folio: small.folio; leaf: small.leaf; rev: small.rev }
        Rectangle { anchors.fill: parent; color: "transparent"; border { width: 1; color: small.look.dark ? Qt.rgba(1, 1, 1, 0.12) : Qt.rgba(0, 0, 0, 0.14) } }
        Glyph { visible: small.moving; anchors { left: parent.left; bottom: parent.bottom; margins: 5 } name: "play"; size: 12; filled: true; color: "#ffffff" }
        Glyph { visible: small.doc !== null && small.doc.marks.some(m => m.leaf === small.leaf); anchors { right: parent.right; rightMargin: 4; top: parent.top; topMargin: -2 } name: "bookmark"; size: 15; filled: true; color: small.look.red }
    }
    Text {
        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 10 + small.tall + 6 }
        width: Math.min(implicitWidth, small.width - 8)
        elide: Text.ElideMiddle
        textFormat: Text.PlainText
        text: (small.paged ? small.label : small.name) + (small.changed && !small.paged ? " •" : "")
        color: small.now ? small.look.text : small.look.quiet
        font { family: small.look.font; pixelSize: 11; weight: small.now ? Font.DemiBold : Font.Normal }
    }
    TapHandler { onTapped: (p, b) => small.pressed(point.modifiers); onDoubleTapped: small.opened() }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => { const at = small.mapToItem(null, p.position.x, p.position.y); small.menued(at.x, at.y) } }
    DragHandler { id: hand; target: null; onActiveChanged: if (active) small.lifted() }
}
