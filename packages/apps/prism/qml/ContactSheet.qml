pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner
import "Held.js" as Held
import "Menus.js" as Menus
import "PageList.js" as PageList

// All pages at once: to look over them, and to put them in order.
FocusScope {
    id: sheet
    required property var look
    required property var doc
    required property var space
    property real above: 52
    property real below: 0
    readonly property real cell: space.cell
    Component.onCompleted: { forceActiveFocus(); Qt.callLater(() => grid.positionViewAtIndex(doc.folio.current, GridView.Contain)) }
    Rectangle { anchors.fill: parent; color: sheet.look.dark ? "#161618" : "#f4f4f6" }
    Carry { id: carry; space: sheet.space }
    GridView {
        id: grid
        readonly property int across: Math.max(1, Math.floor((width - leftMargin - rightMargin) / (sheet.cell + 24)))
        anchors.fill: parent
        topMargin: sheet.above + Corner.PLATE
        bottomMargin: sheet.below + Corner.PLATE
        leftMargin: Corner.PLATE
        rightMargin: Corner.PLATE
        cellWidth: Math.floor((width - leftMargin - rightMargin) / across)
        cellHeight: sheet.cell + 34
        model: sheet.doc.folio
        focus: true
        cacheBuffer: 400
        keyNavigationEnabled: false
        delegate: Leaflet {
            width: grid.cellWidth
            height: grid.cellHeight
            room: sheet.cell
            look: sheet.look
            doc: sheet.doc
            picked: sheet.doc.picks.indexOf(leaf) >= 0
            onPressed: m => { grid.forceActiveFocus(); const p = PageList.chosen(sheet.doc, index, m); if (!(m & Qt.ShiftModifier)) sheet.doc.folio.current = index; sheet.space.pick(p) }
            onOpened: { sheet.space.jump(index) }
            onMenued: (x, y) => { if (sheet.doc.picks.indexOf(leaf) < 0) { sheet.space.pick([]); sheet.doc.folio.current = index } sheet.space.popup(Menus.page(Object.assign({}, sheet.space.now, { picks: sheet.doc.picks.length })), x, y, id => sheet.space.run(id)) }
            onLifted: carry.lift(sheet.doc, PageList.carried(sheet.doc, index), paper)
        }
        TapHandler { onTapped: p => { if (grid.indexAt(p.position.x + grid.contentX, p.position.y + grid.contentY) < 0) sheet.space.pick([]) } }
        Keys.onPressed: e => {
            const by = { [Qt.Key_Left]: -1, [Qt.Key_Right]: 1, [Qt.Key_Up]: -across, [Qt.Key_Down]: across, [Qt.Key_Home]: -1e6, [Qt.Key_End]: 1e6 }[e.key], f = sheet.doc.folio
            if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier)) return
            e.accepted = true
            if (by) {
                const to = Math.max(0, Math.min(f.count - 1, f.current + by))
                if (e.modifiers & Qt.ShiftModifier) { const has = sheet.doc.picks.length ? sheet.doc.picks.slice() : [f.currentLeaf]; for (let i = Math.min(f.current, to); i <= Math.max(f.current, to); ++i) if (has.indexOf(f.leafAt(i)) < 0) has.push(f.leafAt(i)); sheet.space.pick(has) } else sheet.space.pick([])
                f.current = to
                const y = Math.floor(to / across) * cellHeight, top = contentY - originY
                if (y < top + sheet.above || y + cellHeight > top + height - sheet.below) roll.glideTo(y + topMargin - height / 2 + cellHeight / 2)
            } else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) sheet.space.jump(f.current)
            else if ((e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) && sheet.space.now.change && (sheet.doc.picks.length || 1) < f.count) sheet.space.run("page-delete")
            else if (e.key === Qt.Key_Escape && sheet.doc.picks.length) sheet.space.pick([])
            else e.accepted = false
        }
    }
    Scroller { id: roll; anchors.fill: grid; view: grid }
    PinchHandler { target: null; property real from: 180; onActiveChanged: if (active) from = sheet.space.cell; onActiveScaleChanged: if (active) sheet.space.cell = Math.max(90, Math.min(360, from * activeScale)) }
    DropArea {
        id: land
        anchors.fill: parent
        keys: [Held.KIND, "text/uri-list"]
        readonly property int row: Math.max(0, Math.floor((drag.y + grid.contentY - grid.originY) / grid.cellHeight))
        readonly property int column: Math.max(0, Math.min(grid.across, Math.round((drag.x - grid.leftMargin) / grid.cellWidth)))
        readonly property int at: Math.min(sheet.doc.folio.count, row * grid.across + column)
        onDropped: d => PageList.dropped(sheet.doc, d, at, sheet.space.now.change)
        Timer { interval: 16; repeat: true; running: land.containsDrag && (land.drag.y < sheet.above + 40 || land.drag.y > land.height - 40); onTriggered: roll.follow(land.drag.y < sheet.above + 40 ? -8 : 8) }
        Rectangle { visible: land.containsDrag; width: 3; radius: 1.5; height: sheet.cell; x: grid.leftMargin + land.column * grid.cellWidth - 1; y: land.row * grid.cellHeight - (grid.contentY - grid.originY) + 6; color: sheet.look.accent }
    }
}
