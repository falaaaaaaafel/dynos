pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// Files on their way with the pointer. They hang from it and swing by what it accelerates; let go over a folder they fly on
// with the speed they had and fall in, let go over nothing they spring back. Outside of the window the desktop carries them.
Item {
    id: hand
    required property var look
    required property var vault
    property var targetAt: null           // (x, y) → { path, item, name } or null: asked of the window
    property bool held: false
    property var paths: []
    property var entries: []              // the first few, to be seen
    property var over: null               // the target below the pointer
    property string verb: ""              // move copy link
    property real size: 64
    property point origin                 // where they came from
    property point hook                   // the pointer
    property var trail: []                // where it was in the last moments
    property var pose: ({ angle: 0, speed: 0 })
    property var last: null               // speed of the hook in the frame before
    signal dropped(var target, var paths, string verb)
    signal sprung(string path)            // held long enough over a folder: it opens

    anchors.fill: parent

    function take(list, entry, from, at, size) {
        paths = list.paths()
        entries = [entry].concat(list.chosen(6).filter(e => e.path !== entry.path)).slice(0, 3)
        hand.size = Math.max(32, Math.min(96, size))
        origin = Qt.point(from.x, from.y)
        hook = at
        trail = []
        pose = { angle: 0, speed: 0 }
        last = null
        fly.on = false
        held = true
        move(at.x, at.y, 0)
    }
    function choose(modifiers) {
        const alt = modifiers & Qt.AltModifier, command = modifiers & (Qt.ControlModifier | Qt.MetaModifier)
        verb = !over || over.path === "trash:" ? "move" : alt && command ? "link" : alt ? "copy" : command ? "move" : vault.usual(paths, over.path)
    }
    function move(x, y, modifiers) {
        if (x < 0 || y < 0 || x > width || y > height) return leave()
        const now = Date.now()
        hook = Qt.point(x, y)
        trail = trail.filter(m => now - m.t < 90).concat([{ t: now, x: x, y: y }])
        const t = targetAt ? targetAt(x, y) : null
        const own = t && (paths.indexOf(t.path) >= 0 || paths.some(p => t.path.startsWith(p + "/")))
        if ((own ? null : t ? t.path : null) !== (over ? over.path : null) || t && over && t.item !== over.item) { over = own ? null : t; spring.restart() }
        choose(modifiers)
    }
    function speed() {
        if (trail.length < 2) return Qt.point(0, 0)
        const a = trail[0], b = trail[trail.length - 1], dt = Math.max(0.008, (b.t - a.t) / 1000)
        return Date.now() - b.t > 60 ? Qt.point(0, 0) : Qt.point((b.x - a.x) / dt, (b.y - a.y) / dt)
    }
    function drop(modifiers) {
        choose(modifiers)
        spring.stop()
        held = false
        const t = over, v = speed(), home = t && paths.every(p => p.slice(0, p.lastIndexOf("/")) === t.path) && verb === "move"
        over = null
        if (!t || home) return fly.go(origin, v, null)
        const item = t.item, to = item ? mapFromItem(item, item.width / 2, item.height / 2) : Qt.point(hook.x + v.x * 0.05, hook.y + v.y * 0.05 + size / 2)
        fly.go(to, v, t)
        dropped(t, paths, verb)
    }
    function cancel() { spring.stop(); held = false; over = null; fly.go(origin, speed(), null) }
    function leave() {                    // out of the window: from here on the desktop carries them
        spring.stop()
        held = false
        over = null
        const all = paths
        vault.letGo(hand)
        stack.grabToImage(picture => vault.drag(hand, all, picture))
        entries = []
    }
    Timer { id: spring; interval: 800; onTriggered: if (hand.held && hand.over && hand.over.item && hand.over.path.startsWith("/")) hand.sprung(hand.over.path) }

    DropArea {                            // from another window
        anchors.fill: parent
        keys: ["text/uri-list"]
        function look(d) { const t = hand.targetAt ? hand.targetAt(d.x, d.y) : null; if ((t ? t.path : "") !== (hand.over ? hand.over.path : "") || t && hand.over && t.item !== hand.over.item) hand.over = t; d.accepted = t !== null }
        onEntered: d => look(d)
        onPositionChanged: d => look(d)
        onExited: hand.over = null
        onDropped: d => {
            const t = hand.over, files = d.urls.map(String).filter(u => u.startsWith("file:")).map(u => decodeURIComponent(u.replace(/^file:\/\/[^/]*/, "")))
            // Qt asks the portal which files they are, and has none if that does not answer: then lines of text that are paths.
            const local = files.length || d.urls.length ? files : (d.text || "").split("\n").filter(l => l.startsWith("/"))
            hand.over = null
            if (!t || !local.length) return
            // We move them ourselves; told that it was a copy, the other side leaves its files alone.
            hand.dropped(t, local, d.proposedAction === Qt.LinkAction ? "link" : d.supportedActions & Qt.MoveAction ? "" : "copy")
            d.accept(Qt.CopyAction)
        }
    }

    FrameAnimation {
        running: hand.held
        onTriggered: {
            const v = hand.speed(), dt = Math.max(0.001, Math.min(0.05, frameTime)), was = hand.last || v, amount = Newton.world.amount
            hand.last = v
            // Never more than five times its weight: the pointer has no mass and can jump.
            const pull = a => Math.max(-5, Math.min(5, a / dt / Newton.g())) * Newton.g() * amount
            hand.pose = amount > 0 ? Newton.swing(hand.pose, hand.size, pull(v.x - was.x), pull(v.y - was.y), 0.16, dt) : { angle: 0, speed: 0 }
        }
    }

    // Where they fly to: each direction on its own spring, with the speed the hand gave them. A fall has no spring.
    Item {
        id: fly
        property bool on: false
        property var target: null
        property real t: 0
        property point from
        property point speed
        readonly property bool falls: target !== null && target.path === "trash:" && Newton.world.amount > 0
        function go(to, v, target) {
            fly.target = target
            from = hand.hook
            speed = Qt.point(Math.max(-3000, Math.min(3000, v.x)), Math.max(-3000, Math.min(3000, v.y)))
            t = 0
            x_.jump(hand.hook.x); y_.jump(hand.hook.y); shrink.jump(1)
            x_.speed = speed.x; y_.speed = speed.y
            x_.goal = to.x; y_.goal = to.y; shrink.goal = target && target.item ? 0.15 : target ? 0.6 : 1
            on = true
        }
        function land() {
            on = false
            hand.entries = []
            // It lands with its momentum: mass by how many they are, a file being a tenth of the bin.
            if (target && target.item && target.item.receive) target.item.receive(Math.min(9, 0.1 * Math.min(10, hand.paths.length) * Math.hypot(x_.speed, y_.speed) / 60 + 1.5) * Newton.world.amount)
        }
        Body { id: x_; size: hand.size; material: Newton.GEL }
        Body { id: y_; size: hand.size; material: Newton.GEL }
        Body { id: shrink; size: hand.size; material: Newton.STEEL; fine: 0.01 }
        FrameAnimation { running: fly.on; onTriggered: { fly.t += Math.min(frameTime, 0.05); if (fly.falls ? stack.y > hand.height : !x_.moving && !y_.moving || shrink.value < 0.2) fly.land() } }
    }

    Item {
        id: stack
        readonly property point there: !fly.on ? hand.hook : fly.falls && !fly.target.item ? Qt.point(fly.from.x + fly.speed.x * fly.t, fly.from.y + Newton.throwAt(0, fly.speed.y, fly.t).y) : Qt.point(x_.value, y_.value)
        visible: hand.held || fly.on
        x: there.x - width / 2
        y: there.y - 6
        width: hand.size + 20
        height: hand.size + 16
        opacity: fly.on ? Math.min(1, shrink.value * 1.4) : 0.92
        transform: [ Scale { origin.x: stack.width / 2; origin.y: stack.height / 2; xScale: fly.on ? shrink.value : 1; yScale: xScale }, Rotation { origin.x: stack.width / 2; origin.y: 6; angle: -hand.pose.angle * 180 / Math.PI } ]
        Repeater {
            model: hand.entries.length
            FileIcon { required property int index; readonly property int n: hand.entries.length - 1 - index; x: 10 + n * 4; y: 6 + n * 3; size: hand.size; entry: hand.entries[n]; look: hand.look; home: hand.vault.home }
        }
        Rectangle {
            visible: hand.paths.length > 1
            x: parent.width - width + 2
            width: Math.max(20, number.implicitWidth + 11)
            height: 20
            radius: Corner.capsule(height)
            color: hand.look.accent
            Text { id: number; anchors.centerIn: parent; text: hand.paths.length; color: "#ffffff"; font { family: hand.look.font; pixelSize: 12; weight: Font.DemiBold } }
        }
        Rectangle {                       // what letting go would do, if it is not moving
            visible: hand.held && hand.over !== null && hand.verb !== "move"
            x: -2
            width: 20
            height: 20
            radius: Corner.capsule(height)
            color: hand.verb === "copy" ? "#2b8a5c" : "#40566e"
            Glyph { anchors.centerIn: parent; name: hand.verb === "copy" ? "plus" : "link"; size: 13; line: 2.8; color: "#ffffff" }
        }
    }
}
