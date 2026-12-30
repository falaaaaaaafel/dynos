pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "serial.js" as Serial
import "tree.js" as Tree

// A tab: panes that share its room as a tree of splits says. The panes themselves lie flat in here, so none is made
// anew when the tree changes.
Item {
    id: tab
    required property var room
    property string name: ""              // given by the user
    property string profile: ""
    property bool together: false         // what is typed goes to all panes
    property bool zoomed: false           // only the active pane is seen
    property int news: 0                  // since it was last looked at: 1 output, 2 a command that failed
    property var tree: null
    property var panes: ({})              // by their number
    property TermPane active: null
    readonly property int count: Object.keys(panes).length
    readonly property int serial: Serial.next()
    readonly property string title: name || (active && active.session ? active.session.title : "")
    readonly property bool current: room.tab === tab

    anchors.fill: parent
    visible: current
    onCurrentChanged: if (current) news = 0

    readonly property var places: tree ? Tree.layout(tree, 0, 0, width, height, 1) : ({ panes: {}, bars: [] })
    onPlacesChanged: arrange()
    onZoomedChanged: arrange()
    onActiveChanged: if (zoomed) arrange()
    function arrange() {
        for (const id in panes) {
            const p = panes[id], at = zoomed ? { x: 0, y: 0, width: width, height: height } : places.panes[id]
            if (!at) continue
            p.visible = !zoomed || p === active
            p.x = at.x; p.y = at.y; p.width = at.width; p.height = at.height
        }
    }

    Component { id: paneMaker; TermPane {} }
    function make(what) {                 // { folder, command, session, greets }
        const p = paneMaker.createObject(tab, { room: room, tab: tab })
        p.session = what.session || host.open(what.command || [], what.folder || "", what.greets || false)
        p.command = what.command || []
        panes = Object.assign({}, panes, { [p.serial]: p })
        return p
    }
    function begin(what) {
        const grow = t => t.a ? { row: t.row, share: t.share, a: grow(t.a), b: grow(t.b) } : Tree.leaf(make(t).serial)
        tree = grow(what || {})
        active = panes[Tree.panes(tree)[0]]
    }
    function split(row) {
        const from = active, p = make({ folder: from.session.here() })
        zoomed = false
        tree = Tree.split(tree, from.serial, row, p.serial)
        p.unfold(row)
        activate(p.serial)
        room.app.save()
    }
    function close(p) {
        const left = Tree.without(tree, p.serial)
        if (!left) return room.removeTab(tab)
        const order = Tree.panes(tree), at = order.indexOf(p.serial), next = Object.assign({}, panes)
        delete next[p.serial]
        panes = next
        zoomed = false
        if (active === p) active = panes[order[at > 0 ? at - 1 : at + 1]]
        tree = left
        p.leave()
        p.destroy()
        active.take()
        room.app.save()
    }
    function closeAll() {
        const names = busy()
        if (!names.length) return room.removeTab(tab)
        room.current = Array.from(room.tabs).indexOf(tab)
        room.ask.put({ title: "“" + names[0] + "” still runs", yes: "Close", danger: true, then: () => room.removeTab(tab) })
    }
    function leave() { for (const id in panes) panes[id].leave(); destroy() }
    // With `alive` the sessions themselves go along, to another window.
    function describe(alive) {
        const say = t => t.pane === undefined ? { row: t.row, share: t.share, a: say(t.a), b: say(t.b) } : panes[t.pane].describe(alive)
        return { tree: say(tree), name: name, profile: profile }
    }
    function busy() { return Object.values(panes).filter(p => p.session && p.session.busy()).map(p => p.session.program || p.session.title) }

    function has(id) { return panes[id] !== undefined }
    function activate(id) { active = panes[id]; active.take() }
    function step(by) { const all = Tree.panes(tree); activate(all[(all.indexOf(active.serial) + by + all.length) % all.length]) }
    function look_(dx, dy) { const id = Tree.beside(places.panes, active.serial, dx, dy); if (id !== null) { zoomed = false; activate(id) } }
    function zoom() { zoomed = !zoomed && count > 1; active.take() }
    function equal() { tree = Tree.equal(tree); room.app.save() }
    function typed(from, bytes) { if (together) for (const id in panes) if (panes[id] !== from && panes[id].visible) panes[id].session.write(bytes) }
    function pasted(from, text) { if (together) for (const id in panes) if (panes[id] !== from && panes[id].visible) panes[id].session.paste(text) }

    // A bar between two panes is a thing with a mass: the pointer pulls it on a spring, and it does not stop dead.
    Repeater {
        model: tab.zoomed ? 0 : tab.places.bars.length
        Item {
            id: bar
            required property int index
            readonly property var it: tab.places.bars[index] || { x: 0, y: 0, width: 0, height: 0, row: true, path: "", share: 0.5, from: 0, length: 1 }
            x: it.x - (it.row ? 4 : 0)
            y: it.y - (it.row ? 0 : 4)
            width: it.width + (it.row ? 8 : 0)
            height: it.height + (it.row ? 0 : 8)
            z: 5
            Rectangle {
                anchors.centerIn: parent
                width: bar.it.row ? 1 : parent.width
                height: bar.it.row ? parent.height : 1
                color: tab.room.look.line
            }
            HoverHandler { cursorShape: bar.it.row ? Qt.SplitHCursor : Qt.SplitVCursor }
            property real low: 0          // the least and the most of its share, so that both sides keep some letters
            property real began: 0
            Body {
                id: mass
                size: 90
                material: Newton.GLASS
                fine: 0.3
                onValueChanged: if (drag.active || moving) tab.tree = Tree.withShare(tab.tree, bar.it.path, Math.max(bar.low, Math.min(1 - bar.low, value / bar.it.length)))
            }
            DragHandler {
                id: drag
                target: null
                onActiveChanged: if (active) { bar.low = Math.min(0.45, 90 / bar.it.length); bar.began = bar.it.share * bar.it.length; mass.jump(bar.began) } else tab.room.app.save()
                onActiveTranslationChanged: if (active) mass.goal = bar.began + (bar.it.row ? activeTranslation.x : activeTranslation.y)
            }
            TapHandler { onDoubleTapped: tab.equal() }
        }
    }
}
