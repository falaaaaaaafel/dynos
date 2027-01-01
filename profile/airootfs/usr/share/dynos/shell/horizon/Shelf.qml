pragma ComponentBehavior: Bound
import QtQuick
import "../kit"
import "Rows.js" as Rows

// Rows that lie where they say (Rows.js). What draws one of them stays when others come: while somebody types only its words change.
Flickable {
    id: shelf
    property var rows: []
    property int current: -1
    required property Component piece     // has `row`, `index` and `lit`
    property int made: 0
    onRowsChanged: { made = Math.max(made, rows.length); contentHeight = Rows.length(rows) }
    clip: true
    contentWidth: width

    function show(i) {
        const r = rows[i]
        if (!r) return
        const above = i > 0 && rows[i - 1].row === "head" ? rows[i - 1].h : 0
        if (r.y - above < roller.at) roller.glideTo(r.y - above)
        else if (r.y + r.h > roller.at + height) roller.glideTo(r.y + r.h - height)
    }
    function rewind() { roller.stop(); contentY = 0 }

    Repeater {
        model: shelf.made
        Loader {
            id: place
            required property int index
            readonly property var row: shelf.rows[index] || null
            readonly property bool near: !!row && row.y < shelf.contentY + shelf.height + 120 && row.y + row.h > shelf.contentY - 120
            property bool was: false
            onNearChanged: if (near) was = true
            active: was
            visible: near
            x: row ? row.x : 0
            y: row ? row.y : 0
            width: row ? row.w : 0
            height: row ? row.h : 0
            sourceComponent: shelf.piece
            Binding { target: place.item; property: "row"; value: place.row; when: !!place.item && !!place.row }
            Binding { target: place.item; property: "index"; value: place.index; when: !!place.item }
            Binding { target: place.item; property: "lit"; value: place.index === shelf.current; when: !!place.item }
        }
    }
    Scroller { id: roller; parent: shelf.parent; x: shelf.x; y: shelf.y; width: shelf.width; height: shelf.height; visible: shelf.visible; view: shelf }
}
