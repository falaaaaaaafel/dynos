import QtQuick
import "../look"
import "../look/Corner.js" as Corner
import "../physics"
import "../physics/Newton.js" as Newton
import "Ground.js" as Ground
import "Piles.js" as Piles

// A pile on the desktop: its name, how many there are, and the hand on it. Its cards are the files themselves (GroundView), which
// ask it how deep they lie. Open, a plate marks where they came from. It also stands for the files an open pile has no room for.
Item {
    id: pile
    required property var ground
    required property string name         // its key, see Piles.sectionsOf
    readonly property bool more: Piles.isMore(name)
    readonly property bool there: ground.laid.places[name] !== undefined // else it fades, and GroundView takes it away
    readonly property bool faded: !there && seen.value === 0
    readonly property bool open: ground.laid.open[name] === true
    readonly property bool on: ground.chosen.includes(name)
    readonly property var section: ground.sectionNamed(name)
    readonly property int count: more ? (ground.laid.rest[name] || []).length : files.length
    property var files: []                // names, the newest first
    property var line: []                 // the same, but on the way back from far away without those that nobody would see
    readonly property var order: { const o = {}; line.forEach((n, i) => o[n] = i); return o }
    readonly property alias at: turn.value
    property bool held: false             // somebody turns through it, and has not gone away yet
    readonly property int upper: Math.max(0, Math.min(line.length - 1, Math.round(at)))
    readonly property string showing: held && !open && line.length ? line[upper] : "" // then this one is meant, not the pile

    width: Ground.WIDE
    height: Ground.HIGH
    x: flight.x
    y: flight.y
    opacity: seen.value * (ground.carrying && on && !showing ? 0.35 : 1)
    visible: opacity > 0
    Accessible.role: Accessible.ListItem
    Accessible.name: label.text + ", " + label.note
    Accessible.selected: on

    Flight { id: flight }
    Body { id: seen; size: 90; fine: 0.004; goal: 1 }
    Body { id: spread; size: 90; fine: 0.004; goal: pile.open || pile.more ? 1 : 0 }
    Body { id: turn; size: Ground.WIDE; fine: 0.002 }

    // ---- where it lies ----------------------------------------------------------------------------------
    property point cell
    function fly() { const p = ground.laid.places[name]; if (!p) return; const to = Ground.at(ground.grid, p); cell = Qt.point(to.x, to.y); flight.go(to.x, to.y, ground.reachOf()) }
    Connections { target: pile.ground; function onLaidChanged() { pile.fly() } function onCarryingChanged() { pile.leave() } }
    Component.onCompleted: {
        deal()
        fly()
        flight.put(cell.x, cell.y)
        if (ground.filled) { seen.jump(0); spread.jump(0) }
        seen.goal = Qt.binding(() => pile.there ? 1 : 0)
        spread.goal = Qt.binding(() => pile.open || pile.more ? 1 : 0)
        ground.meet(name, pile)
    }
    Component.onDestruction: ground.meet(name, null)
    onFadedChanged: if (faded) Qt.callLater(ground.fill)

    // ---- its cards ----------------------------------------------------------------------------------------
    onSectionChanged: deal()
    function deal() {
        if (!section || section.files.length === files.length && section.files.every((n, i) => n === files[i])) return
        const next = section.files, fresh = next.findIndex(n => ground.known[n] !== undefined) // so many new ones come to lie on those that were here
        const now = line.length ? Piles.follow(line, at, next) : Math.max(0, fresh), way = held ? { line: next, at: now } : Piles.shorten(next, now)
        files = next
        put(way)
        turn.goal = held ? Math.max(0, Math.min(next.length - 1, Math.round(now))) : 0
    }
    function put(way) { line = way.line; turn.jump(way.at) }
    function deepOf(file) { const i = order[file]; return i === undefined ? NaN : i - at }
    readonly property int ahead: hand.containsMouse || held ? Piles.SEEN : 0 // whoever is about to turn it finds the next pictures there
    readonly property int first: Math.floor(at)
    readonly property int last: Math.ceil(at) + ahead
    onFirstChanged: Qt.callLater(ground.fill)
    onLastChanged: Qt.callLater(ground.fill)
    function cards() { return there && !open && !more ? Piles.cards(line, at, ahead) : [] }

    function whole() { if (line.length !== files.length) put({ line: files, at: Piles.follow(line, at, files) }) }
    function turnBy(by, fingers) {
        whole()
        held = true
        if (fingers) turn.jump(Piles.turned(line, at, by)); else turn.goal = Piles.turned(line, turn.goal, by)
        late.restart()
    }
    function settle() { late.stop(); turn.goal = Math.round(turn.goal) }
    function rest() {                     // the newest on top again
        late.stop()
        held = false
        if (at === 0 && turn.goal === 0) return
        const way = Piles.shorten(line, at)
        if (way.line !== line) put(way)
        turn.goal = 0
    }
    Timer { id: late; interval: 90; onTriggered: pile.settle() } // fingers that do not say when they are gone
    readonly property bool turning: turn.moving
    onTurningChanged: if (!turning && !held) whole()
    onOpenChanged: if (open) { late.stop(); held = false; whole(); turn.goal = 0 }
    function leave() { if (held && !hand.containsMouse && !hand.pressed && !ground.carrying) rest() } // the hand has gone away

    // ---- what is seen ----------------------------------------------------------------------------------------
    Rectangle {
        x: (parent.width - width) / 2
        y: 2
        width: Ground.ICON + 10
        height: width
        opacity: pile.on ? 1 : spread.value
        visible: opacity > 0
        radius: Corner.free(width)
        color: label.dark ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.22)
        Glyph { anchors.centerIn: parent; opacity: spread.value; name: pile.more ? "arrow-up-right" : "chevron-down"; size: 28; color: label.dark ? "#101012" : "#ffffff" }
    }
    property string title: ""
    readonly property string said: more ? count ? count + " More in Vault" : "" : section ? section.name : ""
    onSaidChanged: if (said) title = said // while it fades it keeps its name
    Label {
        id: label
        ground: pile.ground
        text: pile.showing || pile.title
        note: pile.more ? "" : pile.showing ? pile.upper + 1 + " of " + pile.count : pile.count === 1 ? "1 item" : pile.count + " items"
        on: pile.on
        spot: pile.cell
    }

    MouseArea {
        id: hand
        property bool more: false
        x: 14
        width: parent.width - 28
        height: label.y + label.high + 4
        enabled: pile.ground.awake && pile.there
        hoverEnabled: true
        onContainsMouseChanged: pile.leave()
        onPressedChanged: pile.leave()
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: m => { const p = mapToItem(pile.ground, m.x, m.y); bundle.from = p; more = pile.ground.press(pile.name, m, p) }
        function menuHere(x, y) { pile.ground.press(pile.name, { button: Qt.RightButton, modifiers: 0 }, mapToItem(pile.ground, x, y)) }
        onClicked: m => {
            if (m.button !== Qt.LeftButton || more) return
            pile.ground.chosen = []
            pile.ground.use(pile.name)
        }
        onDoubleClicked: {}               // the second click of a hand that is used to two: it stays open
        onWheel: w => {
            const x = w.pixelDelta.x, y = w.pixelDelta.y, fingers = x !== 0 || y !== 0
            w.accepted = !pile.open && !pile.more
            if (!w.accepted) return
            if (w.phase === Qt.ScrollEnd) return pile.settle()
            const by = !fingers ? -(w.angleDelta.y || w.angleDelta.x) / 120 : w.phase !== Qt.ScrollMomentum && Math.abs(x) > Math.abs(y) ? -x / Piles.EACH : 0
            if (by) pile.turnBy(by, fingers)
        }
        drag.target: bundle
        drag.threshold: 6
        Bundle { id: bundle; ground: pile.ground; files: pile.ground.picked; Drag.active: hand.drag.active }
    }
}
