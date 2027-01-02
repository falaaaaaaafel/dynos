import QtQuick

// Over a window: one menu at a time, for a button of its bar or for a click in it. MenuLayer { parent: frame; anchors.fill: parent; look: frame.sheetLook }.
Item {
    id: layer
    required property var look
    property var then: null               // (id) => …, for what is chosen
    readonly property alias open: menu.open
    z: 10
    signal ended()
    function show(items, x, y, then) {    // x, y: in this layer
        if (!items.length) return
        layer.then = then
        menu.items = items
        menu.at = Qt.point(x, y)
        menu.open = true
    }
    function below(item, items, then) { const p = item.mapToItem(layer, 0, item.height + 6); show(items, p.x, p.y, then) }
    function end() { if (!menu.open) return; menu.open = false; ended() }
    Shield { anchors.fill: parent; visible: menu.open; onTouched: layer.end() }
    MenuSheet {
        id: menu
        property point at
        look: layer.look
        most: layer.height - 16
        width: implicitWidth
        height: implicitHeight
        x: Math.max(8, Math.min(layer.width - width - 8, at.x))
        y: Math.max(8, Math.min(layer.height - height - 8, at.y))
        leftwards: x + width + 160 > layer.width
        onChosen: item => { const then = layer.then; layer.end(); if (then && item.id !== undefined) then(item.id) }
        onClosed: layer.end()
    }
}
