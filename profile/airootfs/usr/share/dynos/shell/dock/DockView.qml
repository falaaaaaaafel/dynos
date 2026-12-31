pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner

// The Dock, without knowing where its things come from. Every icon is a body: it has a mass, hangs on a spring at
// its place, jumps against gravity, is squashed when it lands, and hands its momentum on to its neighbours.
Item {
    id: dock

    // [{ id, kind: "app" | "line" | "stack" | "window" | "trash", name, source, plate, running, badge, progress, starting }]
    property var items: []
    property real base: 52                // size of an icon
    property real magnified: 1.55         // how much larger under the pointer, 1: not at all
    property string edge: "bottom"        // or left, right
    property bool shown: true
    property real margin: 6               // between the Dock and the edge of the screen
    property Item sky: dock               // where an icon is drawn that is carried around
    property point skyAt: Qt.point(0, 0)  // where the sky begins, seen from here
    required property var look

    signal chosen(string id, int button, int modifiers)
    signal menuWanted(string id, rect place)
    signal ordered(var ids)
    signal takenOut(string id)
    signal pointed(string id, rect place) // "" when the pointer has left
    signal filesDropped(string id, var urls)
    signal sized(real base)               // the separator was pulled

    readonly property bool upright: edge !== "bottom"
    readonly property real gap: base * 0.08
    readonly property real room: base * 0.12 // between the icons and the rim of the glass
    readonly property real span: upright ? height : width
    property var info: ({})
    property string pressed: ""
    property string under: ""             // the one below the pointer
    property alias glass: glass
    readonly property bool busy: clock.running

    // ---- what is in it ------------------------------------------------------------------
    ListModel { id: rows }

    // The windows are read again for every new title. News that changes nothing here must not wake the Dock.
    property string known: ""
    onItemsChanged: {
        const now = JSON.stringify(dock.items)
        if (now === dock.known) return
        dock.known = now
        dock.fill()
    }
    function fill() {
        const info = {}
        for (const one of dock.items)
            info[one.id] = one
        dock.info = info
        for (let i = rows.count - 1; i >= 0; --i) {
            if (!info[rows.get(i).key]) {
                const gone = tiles.itemAt(i)
                if (gone && gone.sim && !gone.sim.gone && dock.started)
                    gone.sim.gone = true   // it shrinks first; step() removes the row
                else if (!gone || !dock.started)
                    rows.remove(i)
            }
        }
        dock.items.forEach((one, i) => {
            let at = -1
            for (let k = 0; k < rows.count; ++k)
                if (rows.get(k).key === one.id) at = k
            if (at < 0)
                rows.insert(Math.min(i, rows.count), { key: one.id })
            else if (at !== i && i < rows.count && !dock.carried)
                rows.move(at, i, 1)
            const tile = tiles.itemAt(Math.min(i, rows.count - 1))
            if (tile && tile.sim) {
                tile.sim.gone = false
                if (one.starting && !tile.sim.air)
                    dock.jump(one.id)
            }
        })
        dock.wake()
    }

    property bool started: false
    property bool settled: false
    Component.onCompleted: {
        dock.started = true
        dock.wake()
    }

    function newSim(old) {
        return { size: { x: dock.base, v: 0 }, grow: { x: old ? 1 : 0, v: 0 }, slot: { x: 0, v: 0 }, flat: { x: 0, v: 0 }, air: null, at: NaN, gone: false, held: false }
    }

    function tileOf(id) {
        for (let i = 0; i < tiles.count; ++i)
            if (tiles.itemAt(i) && tiles.itemAt(i).key === id) return tiles.itemAt(i)
        return null
    }

    // ---- forces from outside --------------------------------------------------------------
    // An app starts: its icon jumps until the first window is there.
    function jump(id) {
        const tile = dock.tileOf(id)
        if (!tile || !tile.sim || tile.sim.air)
            return
        tile.sim.air = { t: 0, speed: Newton.jumpTo(dock.base * 0.85), hits: 0 }
        dock.wake()
    }

    // Something lands in the Dock at this place, for example a window that is put away. `mass` 1 is an icon.
    function land(id, mass) {
        const tile = dock.tileOf(id)
        const speed = Newton.jumpTo(dock.base * 2)
        const all = 4 + rows.count * 0.6   // mass of the Dock, in icons
        dock.sink = { x: dock.sink.x, v: dock.sink.v + speed * Math.min(mass, 4) / all }
        if (tile && tile.sim)
            tile.sim.flat.v -= 5
        dock.wake()
    }

    // An icon is pushed into the row with a speed: as in Newton's cradle the last one flies off, comes back, and
    // sends the first one out again.
    function push(from, speed) {
        const way = Math.sign(speed)
        let last = from
        for (let i = from + way; i >= 0 && i < rows.count; i += way)
            if (dock.info[rows.get(i).key] && dock.info[rows.get(i).key].kind !== "line") last = i
        const end = tiles.itemAt(last)
        if (!end || !end.sim || Math.abs(speed) < 30)
            return
        end.sim.slot.v += speed * Math.pow(0.97, Math.abs(last - from))
        dock.cradle = Math.abs(speed) > 90 && last !== from ? { last: last, first: from, way: way } : null
        dock.wake()
    }
    property var cradle: null

    // ---- the world, one step ----------------------------------------------------------------
    property real pointer: -1             // along the Dock, −1: not here
    property real anchor: 0
    property var sink: ({ x: 0, v: 0 })   // how deep the whole Dock is pushed down
    property var away: ({ x: 0, v: 0 })   // 0: in its place, 1: hidden
    property var carried: null

    function wake() {
        if (dock.started && !clock.running)
            clock.start()
    }
    onPointerChanged: dock.wake()
    onShownChanged: dock.wake()
    onBaseChanged: dock.wake()
    onMagnifiedChanged: dock.wake()
    onWidthChanged: dock.wake()
    onHeightChanged: dock.wake()

    function toward(state, goal, spring, dt) {
        const now = Newton.springAt(spring, state.x - goal, state.v, dt)
        const rest = Math.abs(now.x) < 0.004 * Math.max(1, Math.abs(goal)) && Math.abs(now.v) < 0.05 * Math.max(1, Math.abs(goal))
        state.x = rest ? goal : goal + now.x
        state.v = rest ? 0 : now.v
        return !rest
    }

    function step(dt) {
        let alive = false
        const n = rows.count
        const soft = Newton.springOf(dock.base, { softness: 0.75, damping: 0.8 })
        const slotSpring = Newton.springOf(dock.base * 1.6, Newton.GEL)
        const flatSpring = Newton.springOf(dock.base, Newton.RUBBER)
        const lineSize = dock.base * 0.22

        // Where everything would be without a pointer.
        let length = dock.gap
        const starts = [], bases = []
        for (let i = 0; i < n; ++i) {
            const tile = tiles.itemAt(i)
            if (!tile) return true
            if (!tile.sim) tile.sim = dock.newSim(!dock.settled)
            bases[i] = tile.line ? lineSize : dock.base
            starts[i] = length
            length += (bases[i] + dock.gap) * Math.max(0, tile.sim.grow.x)
        }
        const left = (dock.span - length) / 2
        const here = dock.pointer >= 0 && dock.magnified > 1
        if (here)
            dock.anchor = dock.pointer

        // Sizes: a cosine hill around the pointer, and each icon follows it on its own spring.
        const reach = dock.base * 2.6
        for (let i = 0; i < n; ++i) {
            const tile = tiles.itemAt(i), sim = tile.sim
            const far = Math.abs(left + starts[i] + bases[i] / 2 - dock.pointer) / reach
            const hill = here && !tile.line && far < 1 ? Math.pow(Math.cos(Math.PI / 2 * far), 2) : 0
            alive = dock.toward(sim.size, bases[i] * (1 + (dock.magnified - 1) * hill), soft, dt) || alive
            alive = dock.toward(sim.grow, sim.gone ? 0 : 1, soft, dt) || alive
        }

        // The icon under the pointer stays under it, the others make room to both sides.
        const widths = []
        for (let i = 0; i < n; ++i)
            widths[i] = (tiles.itemAt(i).sim.size.x + dock.gap) * Math.max(0, tiles.itemAt(i).sim.grow.x)
        let k = 0
        while (k < n - 1 && dock.anchor > left + starts[k] + bases[k] + dock.gap / 2)
            ++k
        const part = n ? Math.max(0, Math.min(1, (dock.anchor - left - starts[k]) / (bases[k] || 1))) : 0
        let x = n ? left + starts[k] + part * bases[k] - part * tiles.itemAt(k).sim.size.x : left
        for (let i = 0; i < k; ++i)
            x -= widths[i]
        const from = x - dock.gap

        alive = dock.toward(dock.sink, 0, Newton.springOf(Math.max(length, 200), { softness: 0.9, damping: 0.45 }), dt) || alive
        alive = dock.toward(dock.away, dock.shown ? 0 : 1, Newton.springOf(dock.base * 4, Newton.GLASS), dt) || alive
        const under = dock.margin + dock.room - dock.sink.x - dock.away.x * (dock.base * 1.5 + dock.margin)

        for (let i = 0; i < n; ++i) {
            const tile = tiles.itemAt(i), sim = tile.sim, one = dock.info[tile.key] || {}
            // A new place: it starts from where it was, and its spring brings it there.
            if (!isNaN(sim.at) && sim.jumped !== i && sim.jumped !== undefined)
                sim.slot.x += sim.at - x
            sim.jumped = i
            sim.at = x
            const before = sim.slot.x
            if (dock.toward(sim.slot, 0, slotSpring, dt))
                alive = true
            const c = dock.cradle
            if (c && (i === c.last) && before * c.way > 0 && sim.slot.x * c.way <= 0) {
                // Back with the speed it left with, less what the springs took: the impact goes through the row.
                const speed = sim.slot.v * 0.86
                sim.slot.v *= 0.1
                dock.cradle = null
                Qt.callLater(() => dock.push(c.last, speed))
            }

            let high = 0
            if (sim.air) {
                sim.air.t += dt
                const wait = one.starting === true
                const now = Newton.bounceAt(sim.air.speed, wait ? 0.9999 : 0.5, sim.air.t)
                high = now.y
                if (now.hits > sim.air.hits) {
                    sim.air.hits = now.hits
                    sim.flat.v -= Math.min(7, now.impact / dock.base * 0.5)
                    dock.sink.v += now.impact * 0.02
                    if (!wait && !sim.air.last) { // the app is there: from now on it loses height
                        sim.air = { t: 0, speed: now.impact * 0.5, hits: 0, last: true }
                    }
                }
                if (now.done || sim.air.t > 60)
                    sim.air = null
                alive = true
            }
            alive = dock.toward(sim.flat, 0, flatSpring, dt) || alive
            const shape = Newton.squash(sim.flat.x)
            tile.tall = shape.tall
            tile.wide = shape.wide
            const size = sim.size.x * Math.max(0, sim.grow.x), along = x + sim.slot.x, across = under + high
            tile.width = dock.upright && tile.line ? dock.base : size
            tile.height = tile.line && !dock.upright ? dock.base : size
            tile.x = dock.edge === "left" ? across : dock.edge === "right" ? dock.width - across - tile.width : along
            tile.y = dock.upright ? along : dock.height - across - tile.height
            x += widths[i]
        }
        dock.settled = dock.settled || n > 0 // what comes from now on grows into its place
        for (let i = n - 1; i >= 0; --i)
            if (tiles.itemAt(i).sim.gone && tiles.itemAt(i).sim.grow.x < 0.01) rows.remove(i)

        // The glass: around the icons at rest, longer when they grow.
        const thick = dock.base + 2 * dock.room, deep = dock.margin - dock.sink.x - dock.away.x * (dock.base * 1.5 + dock.margin)
        const a = from - dock.room * 0.4, b = x + dock.room * 0.4
        glass.width = dock.upright ? thick : b - a
        glass.height = dock.upright ? b - a : thick
        glass.x = dock.edge === "left" ? deep : dock.edge === "right" ? dock.width - deep - thick : a
        glass.y = dock.upright ? a : dock.height - deep - thick
        return alive
    }

    FrameAnimation {
        id: clock
        onTriggered: if (!dock.step(Math.min(clock.frameTime, 0.05)) && !dock.carried) clock.stop()
    }

    Pane {
        id: glass
        look: dock.look
        radius: Corner.around(Corner.free(dock.base), dock.room) // the corner of the icons, and the gap around them
        contrast: 1                       // nobody reads on it
        clear: 0.85
    }

    // A small dot below what is running. On the glass, so it stays when the icon jumps.
    Repeater {
        model: rows
        Rectangle {
            required property string key
            required property int index
            readonly property var tile: tiles.count > index ? tiles.itemAt(index) : null
            visible: !!(dock.info[key] && dock.info[key].running) && tile !== null
            width: 4
            height: 4
            radius: 2
            color: dock.look.text
            opacity: 0.75
            x: !tile ? 0 : dock.edge === "left" ? glass.x + 3 : dock.edge === "right" ? glass.x + glass.width - 7 : tile.x + tile.width / 2 - 2
            y: !tile ? 0 : dock.upright ? tile.y + tile.height / 2 - 2 : glass.y + glass.height - 6
        }
    }

    Repeater {
        id: tiles
        model: rows
        DockTile { dock: dock }
    }

    // ---- the name of what is below the pointer ---------------------------------------------
    Pane {
        id: label
        extra: true
        readonly property var tile: dock.under ? dock.tileOf(dock.under) : null
        readonly property var name: dock.under && dock.info[dock.under] ? dock.info[dock.under].name || "" : ""
        look: dock.look
        visible: tile !== null && name !== "" && dock.pressed === ""
        width: words.implicitWidth + 22
        height: 26
        radius: 9
        x: !tile ? 0 : dock.edge === "left" ? tile.x + tile.width + 14 : dock.edge === "right" ? tile.x - width - 14 : tile.x + tile.width / 2 - width / 2
        y: !tile ? 0 : dock.upright ? tile.y + tile.height / 2 - height / 2 : tile.y - height - 10
        Text {
            id: words
            anchors.centerIn: parent
            text: label.name
            color: dock.look.text
            font { family: dock.look.font; pixelSize: 13 }
        }
    }

    // ---- carrying one around -------------------------------------------------------------
    // It hangs from the pointer, swings with every movement, and falls when it is let go outside of the Dock.
    AppIcon {
        id: carriedIcon
        parent: dock.sky
        visible: dock.carried !== null
        width: dock.base * 1.25
        height: width
        z: 10
        sharp: Math.ceil(dock.base * 2.5)
        dark: dock.look.dark
        transform: Rotation { id: turn; origin.x: carriedIcon.width / 2; origin.y: 0 }
    }
    FrameAnimation {
        id: carrying
        running: dock.carried !== null
        onTriggered: {
            const c = dock.carried, dt = Math.min(carrying.frameTime, 0.05)
            if (!c || dt <= 0)
                return
            if (c.falling) {
                c.falling.t += dt
                const way = Newton.throwAt(c.vx, c.vy, c.falling.t)
                carriedIcon.x = c.falling.x + way.x
                carriedIcon.y = c.falling.y + way.y
                turn.angle += c.spin * dt
                if (carriedIcon.y > dock.sky.height + 80 || c.falling.t > 4) {
                    dock.carried = null
                    dock.takenOut(c.id)
                    dock.fill()           // an app that is still open has its place, thrown out or not
                }
                return
            }
            const ease = Math.exp(-dt / 0.03), vx = c.vx * ease + (c.x - c.px) / dt * (1 - ease), vy = c.vy * ease + (c.y - c.py) / dt * (1 - ease)
            const pull = (vx - c.vx) / dt, lift = (vy - c.vy) / dt
            c.hang = Newton.swing(c.hang, dock.base * 0.9, Math.max(-9000, Math.min(9000, pull)), Math.max(-6000, Math.min(1200, lift)), 0.16, dt)
            c.vx = vx
            c.vy = vy
            c.px = c.x
            c.py = c.y
            const at = Qt.point(c.x - dock.skyAt.x, c.y - dock.skyAt.y)
            carriedIcon.x = at.x - carriedIcon.width / 2
            carriedIcon.y = at.y - 4
            turn.angle = c.hang.angle * 180 / Math.PI
        }
    }

    function indexAt(along) {
        for (let i = 0; i < rows.count; ++i) {
            const t = tiles.itemAt(i), a = dock.upright ? t.y : t.x, w = dock.upright ? t.height : t.width
            if (along < a + w + dock.gap / 2) return i
        }
        return rows.count - 1
    }

    MouseArea {
        id: mouse
        anchors.fill: glass
        anchors.margins: -dock.margin
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton | Qt.MiddleButton
        property point down
        property bool far: false
        property real sizing: 0           // the size it had when the separator was taken

        function along(m) { return dock.upright ? m.y + y : m.x + x }
        function idAt(m) { return rows.count ? rows.get(dock.indexAt(along(m))).key : "" }

        onPositionChanged: m => {
            if (sizing) {
                const by = dock.edge === "left" ? m.x - down.x : dock.edge === "right" ? down.x - m.x : down.y - m.y
                return dock.sized(Math.max(28, Math.min(96, sizing + by)))
            }
            if (!dock.carried)
                dock.pointer = along(m)
            const id = idAt(m)
            if (!pressed && id !== dock.under) {
                dock.under = dock.info[id] && dock.info[id].kind !== "line" ? id : ""
                const t = dock.under ? dock.tileOf(id) : null
                dock.pointed(dock.under, t ? Qt.rect(t.x, t.y, t.width, t.height) : Qt.rect(0, 0, 0, 0))
            }
            const c = dock.carried
            if (pressed && !c && dock.pressed && Math.hypot(m.x - down.x, m.y - down.y) > 8 && (dock.info[dock.pressed] || {}).kind === "app") {
                const tile = dock.tileOf(dock.pressed)
                tile.sim.held = true
                tile.sim.air = null
                carriedIcon.source = dock.info[dock.pressed].source || ""
                carriedIcon.plate = dock.info[dock.pressed].plate !== false
                turn.angle = 0
                dock.carried = { id: dock.pressed, x: m.x + x, y: m.y + y, px: m.x + x, py: m.y + y, vx: 0, vy: 0, hang: { angle: 0, speed: 0 } }
                dock.pointer = -1
                dock.under = ""
                dock.pointed("", Qt.rect(0, 0, 0, 0))
            } else if (c && !c.falling) {
                c.x = m.x + x
                c.y = m.y + y
                const off = dock.edge === "left" ? c.x - glass.x - glass.width : dock.edge === "right" ? glass.x - c.x : glass.y - c.y
                mouse.far = off > dock.base * 1.2
                const tile = dock.tileOf(c.id)
                const to = dock.indexAt(along(m)), was = tile ? tile.index : -1
                if (!mouse.far && tile && to !== was && to >= 0 && !["line", "trash", undefined].includes((dock.info[rows.get(to).key] || {}).kind)) {
                    // The neighbour is pushed aside: it gets the speed of the one that comes.
                    const other = tiles.itemAt(to)
                    other.sim.slot.v += Math.max(-400, Math.min(400, c.vx * 0.25))
                    rows.move(was, to, 1)
                    dock.wake()
                }
            }
        }
        onPressed: m => {
            down = Qt.point(m.x, m.y)
            const id = idAt(m)
            if (!dock.info[id])
                return
            if (dock.info[id].kind === "line") {
                if (m.button === Qt.LeftButton) sizing = dock.base
                else dock.menuWanted(id, Qt.rect(m.x + x, glass.y, 1, glass.height))
                return
            }
            dock.pressed = m.button === Qt.LeftButton ? id : ""
            if (m.button === Qt.RightButton) {
                const t = dock.tileOf(id)
                dock.menuWanted(id, Qt.rect(t.x, t.y, t.width, t.height))
            }
        }
        onReleased: m => {
            sizing = 0
            const c = dock.carried && !dock.carried.falling ? dock.carried : null, id = dock.pressed
            dock.pressed = ""
            if (c) {
                const tile = dock.tileOf(c.id)
                if (mouse.far) {
                    c.falling = { t: 0, x: carriedIcon.x, y: carriedIcon.y }
                    c.spin = (c.hang.speed + c.vx / dock.base * 0.4) * 180 / Math.PI
                    if (tile) tile.sim.gone = true
                } else if (tile) {
                    tile.sim.held = false
                    tile.sim.slot = { x: (dock.upright ? c.y : c.x) - tile.sim.at - dock.base / 2, v: 0 }
                    const drop = Math.max(0, (glass.y + glass.height - c.y) - dock.base)
                    tile.sim.air = { t: Newton.jumpTo(drop) / Newton.g(), speed: Newton.jumpTo(drop), hits: 0, last: true }
                    const speed = dock.upright ? c.vy : c.vx
                    dock.carried = null
                    dock.push(tile.index, Math.max(-900, Math.min(900, speed)))
                    const ids = []
                    for (let i = 0; i < rows.count; ++i) ids.push(rows.get(i).key)
                    dock.ordered(ids)
                    dock.fill()
                } else dock.carried = null // its app has ended meanwhile
                mouse.far = false
                dock.wake()
            } else if (id && containsMouse && idAt(m) === id)
                dock.chosen(id, m.button, m.modifiers)
        }
        onExited: if (!pressed) {
            dock.pointer = -1
            dock.under = ""
            dock.pointed("", Qt.rect(0, 0, 0, 0))
        }
    }

    DropArea {
        anchors.fill: mouse
        keys: ["text/uri-list"]
        onPositionChanged: d => dock.pointer = dock.upright ? d.y + y : d.x + x
        onExited: dock.pointer = -1
        onDropped: d => {
            const id = rows.get(dock.indexAt(dock.upright ? d.y + y : d.x + x)).key
            dock.pointer = -1
            dock.land(id, 0.6)
            dock.filesDropped(id, d.urls)
        }
    }
}
