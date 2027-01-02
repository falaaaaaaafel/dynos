pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner

// Folders beside each other: what is chosen in one column opens in the next, and a file shows itself at the end.
FocusScope {
    id: view
    required property var pane
    property var chain: []                // the listing of each column
    property var widths: []
    property int at: 0                    // the column that the keys belong to
    readonly property var list: chain.length ? chain[Math.min(at, chain.length - 1)] : null
    readonly property var board: columns.count > at ? columns.itemAt(at).board : null
    readonly property var file: { const l = list; turn; const e = l && l.picks === 1 ? l.get(l.current) : null; return e && e.path && !e.folder ? e : null }
    property int turn: 0

    function listing(location) {
        const l = pane.vault.listing(), o = pane.options
        l.sort = o.sort || "name"; l.backwards = o.backwards === true; l.grouping = o.grouping || ""; l.foldersFirst = o.foldersFirst !== false; l.hidden = o.hidden === true
        l.location = location
        return l
    }
    function reach(location) {            // from somewhere else: the folder around it and it, as far as it is one
        if (!location || chain.length && chain[chain.length - 1].location === location) return
        chain = [listing(location)]
        at = 0
    }
    function follow(k) {
        turn++
        if (k >= chain.length) return
        const l = chain[k], e = l.picks === 1 ? l.get(l.current) : null, next = chain.slice(0, k + 1)
        if (e && e.folder) next.push(chain[k + 1] && chain[k + 1].location === e.path ? chain[k + 1] : listing(e.path))
        if (next.length === chain.length && next[k + 1] === chain[k + 1]) return
        chain = next
        pane.go(chain[chain.length - 1].location)
    }
    function step(way) {
        const to = at + way
        if (to < 0 || to >= chain.length) return
        at = to
        const l = chain[to]
        if (way > 0 && !l.picks && l.count) l.pick(0)
        columns.itemAt(to).board.forceActiveFocus()
    }
    function target(x, y) {
        const p = row.mapFromItem(view, x, y)
        for (let i = 0; i < columns.count; ++i) { const c = columns.itemAt(i); if (p.x >= c.x && p.x < c.x + c.width) return c.board.target(p.x - c.x, y) }
        return null
    }
    Component.onCompleted: reach(pane.location)
    Connections {
        target: view.pane
        function onLocationChanged() { view.reach(view.pane.location) }
        function onOptionsChanged() { const o = view.pane.options; for (const l of view.chain) { l.sort = o.sort; l.backwards = o.backwards === true; l.grouping = o.grouping || ""; l.foldersFirst = o.foldersFirst !== false; l.hidden = o.hidden === true } }
    }
    Keys.onRightPressed: step(1)
    Keys.onLeftPressed: step(-1)

    Flickable {
        id: flick
        anchors.fill: parent
        contentWidth: Math.max(width, row.width)
        contentHeight: height
        Row {
            id: row
            height: flick.height
            onWidthChanged: if (width > flick.width) scroller.glideTo(width - flick.width)
            Repeater {
                id: columns
                model: view.chain.length
                FocusScope {
                    id: column
                    required property int index
                    readonly property var list: view.chain[index] || null
                    readonly property alias board: field
                    width: view.widths[index] || 220
                    height: row.height
                    Connections { target: column.list; function onPicksChanged() { view.follow(column.index) } function onChanged() { view.turn++ } }
                    Board {
                        id: field
                        anchors { fill: parent; rightMargin: 1 }
                        focus: column.index === view.at
                        look: view.pane.look
                        list: column.list
                        hand: view.pane.hand
                        active: view.pane.active && column.index === view.at
                        lines: true
                        size: 18
                        above: view.pane.above
                        home: view.pane.vault.home
                        cut: view.pane.vault.cut
                        face: LineCell { unfolds: false; leads: true; striped: false }
                        onLooked: { view.at = column.index; view.pane.looked() }
                        onOpened: (i, apart) => view.pane.open(i, apart)
                        onMenu: (i, x, y) => view.pane.menu(i, x, y)
                        onNamed: (path, name) => view.pane.named(path, name)
                    }
                    Rectangle { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 1; color: view.pane.look.line }
                    MouseArea {
                        anchors { right: parent.right; rightMargin: -4; top: parent.top; bottom: parent.bottom }
                        width: 9
                        cursorShape: Qt.SplitHCursor
                        onPositionChanged: m => { const w = Math.max(140, Math.min(600, mapToItem(column, m.x, 0).x)), all = view.widths.slice(); all[column.index] = w; view.widths = all }
                    }
                }
            }
            Item {                        // the file that is chosen
                visible: view.file !== null
                width: visible ? Math.max(260, flick.width - x) : 0
                height: row.height
                Loader { anchors { fill: parent; topMargin: view.pane.above + Corner.PAD; margins: Corner.PAD } active: view.file !== null; sourceComponent: FilePanel { look: view.pane.look; vault: view.pane.vault; path: view.file ? view.file.path : "" } }
            }
        }
    }
    Scroller { id: scroller; anchors.fill: parent; view: flick; sideways: true }
}
