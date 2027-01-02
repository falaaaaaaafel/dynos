pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/physics"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics/Newton.js" as Newton
import "Layout.js" as Layout

// Files on a surface: as icons beside each other, or as lines. Only what can be seen exists, so a folder may hold any
// number of files. All that the pointer does is decided here, by asking Layout.js what lies where.
FocusScope {
    id: board
    required property var look
    required property var list            // a Listing, or something like it
    property var hand: null              // what files are carried with, see Hand.qml
    property bool active: true           // the pane that the keys belong to
    property bool lines: false
    property real size: 64               // of the icons
    property real least: size + 44       // how narrow a cell may get
    property real cell: lines ? 24 : size + 58
    property real above: 0              // room for what lies over the files
    property real below: Corner.PLATE
    property real side: Corner.PLATE
    property real wide: 0                // lines may be wider than the view
    property string home: ""
    property var cut: []
    property string renaming: ""         // the path of the one that gets a new name
    required property Component face     // how one is drawn: IconCell or LineCell
    readonly property alias view: view
    readonly property alias scroller: scroller
    readonly property int across: lines ? 1 : Math.max(1, Math.floor((width - 2 * side) / least))
    readonly property int stripes: Math.ceil(height / cell) + 2
    readonly property var plan: Layout.plan({ sections: list ? list.sections : [], count: list ? list.count : 0, width: Math.max(wide, width), across: across, cell: cell, heading: 34, top: above + Corner.PLATE, bottom: below, side: side })
    readonly property var seen: Layout.range(plan, view.contentY, view.contentY + height)
    property int turn: 0                 // counts changes of what is chosen, for the bindings of the cells
    signal opened(int index, bool apart)  // apart: ⌘ was held
    signal menu(int index, real x, real y) // −1: on nothing
    signal named(string path, string name)
    signal looked()                      // the pointer or the keys were here

    clip: true
    onListChanged: { shown = {}; soon.start() }
    onAcrossChanged: soon.move()
    onSeenChanged: soon.start()
    // Once all bindings know what is new. Unlike Qt.callLater() it ends with the board.
    Timer { id: soon; property bool moves: false; function move() { moves = true; start() } interval: 0; onTriggered: { if (moves) board.settle(); else board.note(); moves = false } }

    Connections {
        target: board.list
        function onChanged() { if (board) { board.turn++; soon.move() } }   // the list outlives a window that closes
        function onPicksChanged() { if (board) board.turn++ }
        function onAppeared(index) { board.show(index) }
        function onLocationChanged() { scroller.stop(); view.contentY = 0; board.renaming = ""; board.shown = {} }
    }

    // ---- making room ------------------------------------------------------------------------------------------------------
    property var shown: ({})             // where each visible one was
    function note() {
        const at = {}
        for (let i = seen.first; i <= seen.last; ++i) { const e = list.get(i); if (e.path) at[e.path] = Layout.place(plan, i) }
        shown = at
    }
    function settle() {                  // those that have another place now go there from the old one
        for (let i = 0; i < slots.count; ++i) {
            const s = slots.itemAt(i), was = s && s.entry ? shown[s.entry.path] : undefined
            if (was && (was.x !== s.spot.x || was.y !== s.spot.y) && Math.abs(was.y - s.spot.y) < height * 1.5) s.come(was)
        }
        note()
    }
    function slotOf(i) { for (let n = 0; n < slots.count; ++n) if (slots.itemAt(n) && slots.itemAt(n).at === i && i >= 0) return slots.itemAt(n); return null }
    function show(i) {
        if (i < 0 || i >= list.count) return
        const y = Layout.place(plan, i).y, most = y - above - Corner.PLATE, least = y + cell + below - height
        if (view.contentY > most) scroller.glideTo(most)
        else if (view.contentY < least) scroller.glideTo(least)
    }
    function toView(p) { return view.contentItem.mapFromItem(board, p.x, p.y) }

    // ---- for what is carried: which folder is at this point -----------------------------------------------------------------
    function target(x, y) {
        const p = toView(Qt.point(x, y)), i = Layout.at(plan, p.x, p.y), e = i >= 0 ? list.get(i) : null, s = slotOf(i)
        if (e && e.folder && s && (lines || s.zone(p.x - s.x, p.y - s.y) !== "")) return { path: e.path, item: s, index: i, name: e.name }
        return list.folder ? { path: list.folder, item: null, index: -1, name: list.title } : null
    }

    Flickable {
        id: view
        anchors.fill: parent
        contentWidth: Math.max(board.wide, width)
        contentHeight: Math.max(height, board.plan.height)

        MouseArea {
            id: touch
            property int from: -1
            property point start
            property bool band: false
            property bool again: false   // it was chosen already: a click that does not move chooses it alone, or names it
            width: view.contentWidth
            height: view.contentHeight
            acceptedButtons: Qt.LeftButton | Qt.RightButton
            preventStealing: true
            function zone(i, x, y) { const s = board.slotOf(i); return s ? s.zone(x - s.x, y - s.y) : "" }
            onPressed: m => {
                board.forceActiveFocus()
                board.looked()
                scroller.stop()
                const i = Layout.at(board.plan, m.x, m.y), z = zone(i, m.x, m.y), hit = i >= 0 && (z !== "" || board.lines), more = (m.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0
                start = Qt.point(m.x, m.y)
                from = -1
                band = false
                again = false
                naming.stop()
                if (z === "fold") return board.list.unfold(i, !board.list.get(i).open)
                if (m.button === Qt.RightButton) {
                    if (!hit) board.list.pickNone(); else if (!board.list.isPicked(i)) board.list.pick(i)
                    const p = mapToItem(null, m.x, m.y)
                    return board.menu(hit ? i : -1, p.x, p.y)
                }
                if (z !== "") from = i
                if (hit) { again = board.list.isPicked(i) && !more && !(m.modifiers & Qt.ShiftModifier); if (!again) board.list.pick(i, more, (m.modifiers & Qt.ShiftModifier) !== 0) }
                else if (!more) board.list.pickNone()
                board.list.holdPicks()
            }
            onPositionChanged: m => {
                if (!(m.buttons & Qt.LeftButton)) return
                if (board.hand && board.hand.held) { const p = mapToItem(board.hand, m.x, m.y); return board.hand.move(p.x, p.y, m.modifiers) }
                if (!band && Math.hypot(m.x - start.x, m.y - start.y) < 6) return
                if (!band && from >= 0) {
                    const s = board.slotOf(from), p = mapToItem(board.hand, m.x, m.y)
                    if (board.hand && s) board.hand.take(board.list, s.entry, s.mapToItem(board.hand, s.width / 2, board.lines ? s.height / 2 : board.size / 2), p, board.size)
                    return
                }
                band = true
                rubber.to = Qt.point(m.x, m.y)
                rubber.choose((m.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0)
                edge.restart()
            }
            onReleased: m => {
                edge.stop()
                if (board.hand && board.hand.held) return board.hand.drop(m.modifiers)
                if (again && !band && m.button === Qt.LeftButton) {
                    if (board.list.picks > 1) board.list.pick(from >= 0 ? from : Layout.at(board.plan, m.x, m.y))
                    else if (zone(from, m.x, m.y) === "name") naming.start()
                }
                band = false
            }
            onCanceled: { edge.stop(); band = false; if (board.hand && board.hand.held) board.hand.cancel() }
            onDoubleClicked: m => {
                naming.stop()
                const i = Layout.at(board.plan, m.x, m.y), z = zone(i, m.x, m.y)
                if (m.button === Qt.LeftButton && i >= 0 && z !== "fold" && (z !== "" || board.lines)) board.opened(i, (m.modifiers & (Qt.ControlModifier | Qt.MetaModifier)) !== 0)
            }
            Timer { id: naming; interval: 550; onTriggered: board.rename() }
            Timer {                       // near an edge the page comes along
                id: edge
                interval: 16
                repeat: true
                onTriggered: {
                    const y = rubber.to.y - view.contentY, by = y < board.above + 20 ? y - board.above - 20 : y > board.height - 20 ? y - board.height + 20 : 0
                    const to = Math.max(0, Math.min(view.contentHeight - view.height, view.contentY + by * 0.4))
                    if (to === view.contentY) return
                    rubber.to.y += to - view.contentY
                    view.contentY = to
                    rubber.choose(false)
                }
            }
        }

        Repeater {
            model: board.plan.groups
            Text {
                required property var modelData
                visible: modelData.title !== ""
                x: Corner.PAD
                y: modelData.head + 12
                textFormat: Text.PlainText
                text: modelData.title
                color: board.look.quiet
                font { family: board.look.font; pixelSize: 12; weight: Font.DemiBold }
                Rectangle { anchors { left: parent.right; leftMargin: 10; verticalCenter: parent.verticalCenter } width: Math.max(0, board.width - 2 * Corner.PAD - parent.width - 10); height: 1; color: board.look.line }
            }
        }

        Repeater {
            id: slots
            model: board.stripes * board.across
            Item {
                id: slot
                required property int index
                // The slots go round: the one that leaves above comes back below, and the others keep what they show.
                readonly property int at: { const f = board.seen.first, n = slots.model, i = f + ((index - f) % n + n) % n; return i <= board.seen.last ? i : -1 }
                readonly property var entry: at < 0 ? null : (board.turn, board.list.get(at))
                readonly property point spot: at < 0 ? Qt.point(0, 0) : Layout.place(board.plan, at)
                readonly property bool picked: at >= 0 && (board.turn, board.list.isPicked(at))
                property point gap
                function come(was) { gap = Qt.point(was.x - spot.x, was.y - spot.y); away.jump(1); away.goal = 0 }
                function zone(x, y) { return cell.item ? cell.item.zone(x, y) : "" }
                function receive(momentum) { if (cell.item) cell.item.receive(momentum) }
                Body { id: away; size: board.lines ? 30 : board.size; material: board.lines ? Newton.STEEL : Newton.GLASS; fine: 0.002 }
                visible: !!entry && entry.path !== undefined
                x: spot.x + gap.x * away.value
                y: spot.y + gap.y * away.value
                width: board.plan.pitch
                height: board.cell
                Loader {
                    id: cell
                    anchors.fill: parent
                    sourceComponent: board.face
                    active: slot.visible || item !== null
                    onLoaded: {
                        item.look = Qt.binding(() => board.look)
                        item.entry = Qt.binding(() => slot.entry || {})
                        item.odd = Qt.binding(() => slot.at % 2 === 1)
                        item.picked = Qt.binding(() => slot.picked)
                        item.active = Qt.binding(() => board.active)
                        item.size = Qt.binding(() => board.size)
                        item.home = Qt.binding(() => board.home)
                        item.pale = Qt.binding(() => !!slot.entry && board.cut.indexOf(slot.entry.path) >= 0)
                        item.receiving = Qt.binding(() => !!board.hand && board.hand.over !== null && board.hand.over.item === slot)
                        item.renaming = Qt.binding(() => !!slot.entry && board.renaming !== "" && slot.entry.path === board.renaming)
                    }
                    Connections {
                        target: cell.item
                        ignoreUnknownSignals: true
                        function onNamed(name) { const path = board.renaming; board.renaming = ""; board.forceActiveFocus(); if (path && name) board.named(path, name) }
                    }
                }
            }
        }

        Rectangle {                       // the rubber band
            id: rubber
            property point to
            visible: touch.band
            x: Math.min(touch.start.x, to.x)
            y: Math.min(touch.start.y, to.y)
            width: Math.abs(to.x - touch.start.x)
            height: Math.abs(to.y - touch.start.y)
            color: Qt.alpha(board.look.accent, 0.14)
            border { width: 1; color: Qt.alpha(board.look.accent, 0.55) }
            function choose(toggle) { board.list.pickMany(Layout.inside(board.plan, x, y, width, height, board.lines ? 0 : (board.plan.pitch - board.size) / 2), toggle) }
        }
    }
    Scroller { id: scroller; anchors { fill: parent; topMargin: board.above } view: view; covered: board.above > 0 }

    function rename() { if (list.picks === 1 && list.current >= 0) { show(list.current); renaming = list.get(list.current).path } }

    // ---- keys -----------------------------------------------------------------------------------------------------------------
    property string typed: ""
    Timer { id: forget; interval: 900; onTriggered: board.typed = "" }
    function walk(dx, dy, range) { const i = Layout.step(plan, list.current, dx, dy); if (i >= 0) { list.pick(i, false, range); show(i) } }
    Keys.onPressed: e => {
        const range = (e.modifiers & Qt.ShiftModifier) !== 0, page = Math.max(1, Math.floor(height / cell) - 1)
        if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier)) { typed = ""; return }
        looked()
        e.accepted = true
        if (e.key === Qt.Key_Down) walk(0, 1, range)
        else if (e.key === Qt.Key_Up) walk(0, -1, range)
        else if (e.key === Qt.Key_Right && lines) { if (list.current >= 0 && list.get(list.current).folder && list.unfold) list.unfold(list.current, true); else e.accepted = false }
        else if (e.key === Qt.Key_Left && lines) { if (list.current >= 0 && list.get(list.current).open) list.unfold(list.current, false); else e.accepted = false }
        else if (e.key === Qt.Key_Right) walk(1, 0, range)
        else if (e.key === Qt.Key_Left) walk(-1, 0, range)
        else if (e.key === Qt.Key_Home) scroller.glideTo(0)
        else if (e.key === Qt.Key_End) scroller.glideTo(view.contentHeight)
        else if (e.key === Qt.Key_PageDown) scroller.glideTo(view.contentY + page * cell)
        else if (e.key === Qt.Key_PageUp) scroller.glideTo(view.contentY - page * cell)
        else if (e.text.length === 1 && e.text > " " || e.text === " " && typed !== "") { // the first letters of a name
            typed += e.text
            forget.restart()
            const i = list.seek(typed)
            if (i >= 0) { list.pick(i); show(i) }
        } else e.accepted = false
    }
}
