import QtQuick

// Where the pointer was pressed last, for what comes out of it. It lies over all that is in its parent, the window, and only watches:
// whoever is pressed gets the press as ever. From below it would not hear of a press that somebody took.
Item {
    id: hand
    property real when: 0
    property point last
    anchors.fill: parent
    z: 10000
    PointHandler {
        id: watch
        target: null
        acceptedButtons: Qt.AllButtons
        onActiveChanged: if (active) { hand.last = point.position; hand.when = Date.now() }
    }

    // Lets a pane (MorphPane.qml) that opens now come out of it, or out of `else_` or its middle if it was a key that opened it.
    function bear(pane, else_) { pane.outOfPoint(Date.now() - when < 700 ? mapToItem(pane.parent, last.x, last.y) : else_ || null) }
}
