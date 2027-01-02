pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner
import "Marks.js" as Marks
import "Turn.js" as Turn

// The Dock, without knowing where its things come from. It stands still: nothing in it swings past its place (every spring has
// ζ = 1), what lands on it does not move it, and while the pointer goes along it only the icons change, never its two ends.
Item {
    id: dock

    // [{ id, kind: "app" | "line" | "stack" | "window" | "trash", name, source, plate, running, windows, front, urgent, badge, progress, starting }]
    property var items: []
    property real base: 52                // size of an icon
    property real magnified: 1.55         // how much larger under the pointer, 1: not at all
    property int sharp: Math.ceil(base * magnified / 32) * 64 // dots of the pictures: in steps, for each other size reads them all again
    property string edge: "bottom"        // or left, right
    property bool shown: true
    property bool dims: false             // apps that are not open are a little fainter
    property real margin: 6               // between the Dock and the edge of the screen
    property Item sky: dock               // where an icon is drawn that is carried around
    property point skyAt: Qt.point(0, 0)  // where the sky begins, seen from here
    required property var look

    signal chosen(string id, int button, int modifiers)
    signal menuWanted(string id, rect place, point hand)
    signal ordered(var ids)
    signal takenOut(string id)
    signal pointed(string id, rect place) // "" when the pointer has left
    signal filesDropped(string id, var urls)
    signal sprung(string id)              // a file was held over an app that is open
    signal sized(real base)               // the separator was pulled
    signal turned(string id, int steps)   // the wheel over an app, up is more
    property bool wheels: false           // somebody listens to that
    property bool hushed: false           // something else says the name of what is below the pointer
    property var word: null               // { id, text }: said instead of what the app does, for a moment
    onWordChanged: if (word) quiet.restart()
    Timer { id: quiet; interval: 1400; onTriggered: dock.word = null }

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
        // What leaves keeps its place until it is gone: the others stand around it.
        const leaves = k => k < rows.count && !info[rows.get(k).key]
        let i = 0
        dock.items.forEach(one => {
            let at = -1
            for (let k = 0; k < rows.count; ++k)
                if (rows.get(k).key === one.id) at = k
            while (leaves(i)) ++i
            if (at < 0)
                rows.insert(Math.min(i, rows.count), { key: one.id })
            else if (at !== i && i < rows.count && !dock.carried)
                rows.move(at, i, 1)
            const tile = tiles.itemAt(Math.min(i, rows.count - 1))
            ++i
            if (tile && tile.sim) {
                tile.sim.gone = false
                if (!one.starting) delete dock.leapt[one.id]
                else if (!dock.leapt[one.id]) dock.jump(one.id)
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
        return { grow: { x: old ? 1 : 0, v: 0 }, slot: { x: 0, v: 0 }, flat: { x: 0, v: 0 }, air: null, at: NaN, gone: false, held: false }
    }

    function tileOf(id) {
        for (let i = 0; i < tiles.count; ++i)
            if (tiles.itemAt(i) && tiles.itemAt(i).key === id) return tiles.itemAt(i)
        return null
    }

    // ---- forces from outside --------------------------------------------------------------
    // An app starts: its icon jumps, once. Until its first window is there the computer has better things to do than to draw more of them.
    property var leapt: ({})              // those that start and have jumped
    function jump(id) {
        const tile = dock.tileOf(id)
        if (!tile || !tile.sim || tile.sim.air)
            return
        dock.leapt[id] = true
        tile.sim.air = { t: 0, speed: Newton.jumpTo(dock.base * 0.7) }
        dock.wake()
    }

    // Something lands in the Dock at this place, for example a window that is put away: its icon gives way once.
    function land(id) {
        const tile = dock.tileOf(id)
        if (!tile || !tile.sim)
            return
        tile.sim.flat.v -= 5
        dock.wake()
    }

    // ---- the world, one step ----------------------------------------------------------------
    property real pointer: -1             // along the Dock, −1: not here
    property var anchor: ({ x: 0, v: 0 }) // where the hill stands: at the pointer, or where it was last
    property var swell: ({ x: 0, v: 0 })  // how high the hill is, 0 to 1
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
        const calm = (softness, size) => Newton.springOf(size || dock.base, { softness: softness, damping: 1 })
        const soft = calm(0.9), slotSpring = calm(0.9, dock.base * 1.6), flatSpring = calm(0.9)
        const lineSize = dock.base * 0.22

        // Where everything is without a pointer.
        let length = dock.gap
        const starts = [], sizes = []
        for (let i = 0; i < n; ++i) {
            const tile = tiles.itemAt(i)
            if (!tile) return true
            if (!tile.sim) tile.sim = dock.newSim(!dock.settled)
            alive = dock.toward(tile.sim.grow, tile.sim.gone ? 0 : 1, soft, dt) || alive
            const grown = Math.max(0, tile.sim.grow.x)
            sizes[i] = (tile.line ? lineSize : dock.base) * grown
            starts[i] = length
            length += sizes[i] + dock.gap * grown
        }
        const left = (dock.span - length) / 2

        // The pointer lifts a hill of cos² under the Dock, and every edge moves by the area of the hill between it and the pointer.
        // So what is under the pointer stays there, all icons share one smooth movement, and the whole hill, which is what the
        // Dock is longer by, is the same wherever the pointer is.
        const here = dock.pointer >= 0 && dock.magnified > 1
        if (here && dock.swell.x < 0.02)
            dock.anchor = { x: dock.pointer, v: 0 }
        else if (here)
            alive = dock.toward(dock.anchor, dock.pointer, calm(0.35), dt) || alive
        alive = dock.toward(dock.swell, here ? 1 : 0, soft, dt) || alive
        const reach = dock.base * 2.7, half = dock.base / 2
        const height = (dock.magnified - 1) * dock.base / (half + reach / Math.PI * Math.sin(Math.PI * half / reach)) * dock.swell.x
        const moved = at => {
            const u = Math.max(-reach, Math.min(reach, at - dock.anchor.x))
            return at + height * (u / 2 + reach / (2 * Math.PI) * Math.sin(Math.PI * u / reach))
        }

        alive = dock.toward(dock.away, dock.shown ? 0 : 1, calm(0.55, dock.base * 4), dt) || alive
        const lower = dock.away.x * (dock.base * 1.5 + dock.margin), under = dock.margin + dock.room - lower

        for (let i = 0; i < n; ++i) {
            const tile = tiles.itemAt(i), sim = tile.sim, one = dock.info[tile.key] || {}
            const x = moved(left + starts[i]), size = Math.max(0, moved(left + starts[i] + sizes[i]) - x)
            // A new place: it starts from where it was, and its spring brings it there.
            if (!isNaN(sim.at) && sim.jumped !== i && sim.jumped !== undefined)
                sim.slot.x += sim.at - x
            sim.jumped = i
            sim.at = x
            alive = dock.toward(sim.slot, 0, slotSpring, dt) || alive

            let high = 0
            if (sim.air) {
                sim.air.t += dt
                const whole = 2 * sim.air.speed / Newton.g()
                if (sim.air.t >= whole)
                    sim.air = null
                if (sim.air)
                    high = Math.max(0, sim.air.speed * sim.air.t - Newton.g() * sim.air.t * sim.air.t / 2)
                alive = true
            }
            alive = dock.toward(sim.flat, 0, flatSpring, dt) || alive
            const shape = Newton.squash(sim.flat.x)
            tile.tall = shape.tall
            tile.wide = shape.wide
            const small = tile.line ? 0 : (1 - Math.min(1, sim.grow.x)) * dock.base / 2 // it comes out of its middle, and goes back there
            const along = x + sim.slot.x, across = under + high + small
            tile.width = dock.upright && tile.line ? dock.base : size
            tile.height = tile.line && !dock.upright ? dock.base : size
            tile.x = dock.edge === "left" ? across : dock.edge === "right" ? dock.width - across - tile.width : along
            tile.y = dock.upright ? along : dock.height - across - tile.height
        }
        dock.settled = dock.settled || n > 0 // what comes from now on grows into its place
        for (let i = n - 1; i >= 0; --i)
            if (tiles.itemAt(i).sim.gone && tiles.itemAt(i).sim.grow.x < 0.01) rows.remove(i)

        // The glass: around the icons at rest, longer when they grow.
        const thick = dock.base + 2 * dock.room, deep = dock.margin - lower
        const a = moved(left) - dock.room * 0.4, b = moved(left + length) + dock.room * 0.4
        glass.width = dock.upright ? thick : b - a
        glass.height = dock.upright ? b - a : thick
        glass.x = dock.edge === "left" ? deep : dock.edge === "right" ? dock.width - deep - thick : a
        glass.y = dock.upright ? a : dock.height - deep - thick
        return alive
    }

    Beat {
        id: clock
        onTick: dt => { if (!dock.step(dt) && !dock.carried) clock.stop() }
    }

    Pane {
        id: glass
        look: dock.look
        radius: Corner.around(Corner.free(dock.base), dock.room) // the corner of the icons, and the gap around them
        contrast: 1                       // nobody reads on it
        clear: 0.85
    }

    // What is running has its marks below it (Marks.js). On the glass, so they stay when the icon jumps.
    Repeater {
        model: rows
        Mark {
            required property string key
            required property int index
            readonly property var tile: tiles.count > index ? tiles.itemAt(index) : null
            one: tile && dock.info[key] || null
            look: dock.look
            base: dock.base
            upright: dock.upright
            x: !tile ? 0 : dock.edge === "left" ? glass.x + 3 : dock.edge === "right" ? glass.x + glass.width - 3 - width : tile.x + tile.width / 2 - width / 2
            y: !tile ? 0 : dock.upright ? tile.y + tile.height / 2 - height / 2 : glass.y + glass.height - 2 - height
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
        readonly property string key: dock.aim || dock.under
        readonly property var one: dock.info[key] || null
        readonly property var tile: one ? dock.tileOf(key) : null
        readonly property string name: !one ? "" : one.kind === "line" ? "Add to Dock" : one.name || ""
        look: dock.look
        readonly property string told: dock.word && dock.word.id === key ? dock.word.text : ""
        visible: tile !== null && name !== "" && dock.pressed === "" && (!dock.hushed || told !== "")
        width: words.implicitWidth + (state.text ? state.implicitWidth + 7 : 0) + 22
        height: 26
        radius: 9
        x: !tile ? 0 : dock.edge === "left" ? tile.x + tile.width + 14 : dock.edge === "right" ? tile.x - width - 14 : tile.x + tile.width / 2 - width / 2
        y: !tile ? 0 : dock.upright ? tile.y + tile.height / 2 - height / 2 : tile.y - height - 10
        Text {
            id: words
            x: 11
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: label.name
            color: dock.look.text
            font { family: dock.look.font; pixelSize: 13 }
        }
        Text {
            id: state
            x: words.x + words.width + 7
            anchors.verticalCenter: parent.verticalCenter
            textFormat: Text.PlainText
            text: label.told || (dock.aim ? "" : Marks.wordsOf(label.one))
            color: dock.look.quiet
            font: words.font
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
        Parts { id: carriedParts; anchors.fill: parent; dark: dock.look.dark; sharp: 64 }
        transform: Rotation { id: turn; origin.x: carriedIcon.width / 2; origin.y: 0 }
    }
    Beat {
        running: dock.carried !== null
        onTick: dt => {
            const c = dock.carried
            if (!c)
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

    // What may be carried, and among which others it goes: apps among apps, own folders among those.
    function kin(id) { const one = dock.info[id]; return !one ? "" : one.kind === "app" ? "app" : one.own ? "own" : "" }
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
        function idAt(m) { return dock.keyAt(along(m)) }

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
            if (pressed && !c && dock.pressed && Math.hypot(m.x - down.x, m.y - down.y) > 8 && dock.kin(dock.pressed) !== "") {
                const tile = dock.tileOf(dock.pressed)
                tile.sim.held = true
                tile.sim.air = null
                carriedIcon.source = dock.info[dock.pressed].source || ""
                carriedIcon.plate = dock.info[dock.pressed].plate !== false
                carriedParts.parts = dock.info[dock.pressed].parts || []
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
                if (!mouse.far && tile && to !== was && to >= 0 && dock.kin(rows.get(to).key) === dock.kin(c.id)) {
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
                else menuHere(m.x, m.y)
                return
            }
            dock.pressed = m.button === Qt.LeftButton ? id : ""
            if (m.button === Qt.RightButton) menuHere(m.x, m.y)
        }
        function menuHere(px, py) {
            const id = idAt({ x: px, y: py }), what = dock.info[id]
            if (!what) return
            const t = what.kind === "line" ? { x: px + x, y: glass.y, width: 1, height: glass.height } : dock.tileOf(id)
            dock.menuWanted(id, Qt.rect(t.x, t.y, t.width, t.height), Qt.point(px + x, py + y))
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
                    tile.sim.air = drop > 0 ? { t: Newton.jumpTo(drop) / Newton.g(), speed: Newton.jumpTo(drop) } : null
                    dock.carried = null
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
        property real rest: 0             // of a notch
        onWheel: w => {
            const one = dock.info[dock.under]
            if (!dock.wheels || !one || one.kind !== "app" || !one.running) return
            const now = Turn.turned(rest, w.angleDelta.y)
            rest = now.rest
            if (now.steps) dock.turned(dock.under, now.steps)
        }
        onExited: if (!pressed) {
            dock.pointer = -1
            dock.under = ""
            dock.pointed("", Qt.rect(0, 0, 0, 0))
        }
    }

    // Files are carried over it, and stay above one of its things for a while.
    property string aim: ""               // what they are above
    // The separator is thin; whoever brings a folder gets a little more of it (`near`).
    function keyAt(along, near) {
        for (let i = 0; near && i < rows.count; ++i) {
            const t = tiles.itemAt(i), middle = !t || !t.line ? NaN : dock.upright ? t.y + t.height / 2 : t.x + t.width / 2
            if (Math.abs(along - middle) < dock.base * 0.3) return rows.get(i).key
        }
        return rows.count ? rows.get(dock.indexAt(along)).key : ""
    }
    function fileOver(along) {
        dock.pointer = along
        const id = keyAt(along, true)
        if (id === dock.aim) return
        dock.aim = id
        if (Marks.springs(dock.info[id])) held.restart(); else held.stop()
    }
    function fileGone() { dock.aim = ""; held.stop(); dock.pointer = -1 }
    Timer { id: held; interval: Marks.HELD; onTriggered: if (dock.aim) dock.sprung(dock.aim) }
    DropArea {
        anchors.fill: mouse
        keys: ["text/uri-list"]
        function along(d) { return dock.upright ? d.y + y : d.x + x }
        onPositionChanged: d => dock.fileOver(along(d))
        onExited: dock.fileGone()
        onDropped: d => {
            const id = dock.keyAt(along(d), true)
            dock.fileGone()
            if (!id) return
            dock.land(id)
            dock.filesDropped(id, d.urls)
        }
    }
}
