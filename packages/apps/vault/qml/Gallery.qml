pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner

// One file large, and all of them in a strip below it.
FocusScope {
    id: view
    required property var pane
    readonly property var list: pane.main
    readonly property var board: null
    property int turn: 0
    readonly property int at: { turn; return list.current }
    readonly property var entry: { turn; const e = at >= 0 ? list.get(at) : null; return e && e.path ? e : null }
    function target(x, y) { return list.folder ? { path: list.folder, item: null, index: -1, name: list.title } : null }
    function choose(i, more, range) { if (i < 0 || i >= list.count) return; list.pick(i, more, range); strip.positionViewAtIndex(i, ListView.Contain) }
    Connections {
        target: view.list
        function onChanged() { view.turn++; if (view.list.current < 0 && view.list.count) view.list.pick(0) }
        function onPicksChanged() { view.turn++ }
        function onAppeared(i) { strip.positionViewAtIndex(i, ListView.Contain) }
    }
    Component.onCompleted: if (list.current < 0 && list.count) list.pick(0)
    Keys.onRightPressed: e => choose(at + 1, false, (e.modifiers & Qt.ShiftModifier) !== 0)
    Keys.onLeftPressed: e => choose(at - 1, false, (e.modifiers & Qt.ShiftModifier) !== 0)

    FilePanel {
        anchors { left: parent.left; right: parent.right; top: parent.top; bottom: strip.top; margins: Corner.PAD; topMargin: view.pane.above + Corner.PAD; bottomMargin: 12 }
        visible: view.entry !== null
        look: view.pane.look
        vault: view.pane.vault
        path: view.entry ? view.entry.path : ""
        beside: width > 620
        TapHandler { onDoubleTapped: view.pane.open(view.at) }
    }
    ListView {
        id: strip
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
        height: 84
        leftMargin: Corner.PLATE
        rightMargin: Corner.PLATE
        orientation: ListView.Horizontal
        model: view.list.count
        reuseItems: true
        delegate: Item {
            id: one
            required property int index
            readonly property var entry: (view.turn, view.list.get(index))
            readonly property bool picked: (view.turn, view.list.isPicked(index))
            width: 72
            height: 84
            Rectangle { anchors { fill: parent; margins: 3; bottomMargin: 9 } radius: Corner.free(height); color: one.picked ? view.pane.look.chosen : "transparent" }
            FileIcon { anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 10 } size: 58; entry: one.entry.path ? one.entry : null; look: view.pane.look; home: view.pane.vault.home; pale: view.pane.vault.cut.indexOf(one.entry.path) >= 0 }
            TapHandler {
                id: touch
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onTapped: (p, button) => {
                    view.forceActiveFocus()
                    view.pane.looked()
                    if (button === Qt.LeftButton) return view.choose(one.index, (touch.point.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0, (touch.point.modifiers & Qt.ShiftModifier) !== 0)
                    if (!one.picked) view.choose(one.index)
                    const at = one.mapToItem(null, p.position.x, p.position.y)
                    view.pane.menu(one.index, at.x, at.y)
                }
                onDoubleTapped: view.pane.open(one.index, (touch.point.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0)
            }
        }
        Rectangle { parent: strip; anchors { left: parent.left; right: parent.right; top: parent.top } height: 1; color: view.pane.look.line }
    }
    Scroller { anchors.fill: strip; view: strip; sideways: true }
}
