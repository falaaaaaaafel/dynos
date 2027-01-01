pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Beat.js" as Beats
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner
import "Spread.js" as Spread

// Mission Control, the windows of one app, and the empty desktop. It lies over everything and begins with pictures of
// the windows exactly where they are; each then moves on a spring of its own, a large one more slowly than a small one.
// While fingers are on the trackpad they lead (`hold`), and when they leave, the windows go on with their speed.
//
// Nobody may see where the windows end and the pictures begin. So nothing is shown before every picture is there; then they
// cover the windows (`covering`), and the windows step out of sight below them in that same picture (`laid`, hyprland.lua). The next
// one is the first step of the way. Where the panel was there already, the windows have to say first that they are `away`. Back the
// same way; but a picture is solid where the window has glass, so there it fades into the window below it (`melt`). What is not a window stays what it is: the wallpaper, the Dock and the bar are never drawn here.
Item {
    id: mission
    required property var look
    property var windows: []              // [{ address, title, x, y, w, h, edge, active, full, source, plate, handle, desktop }], the last used first; `edge`: WindowPicture.qml, `depth`: what lies higher has more, `app`
    property var desktops: []             // [{ id, name }]
    property int desktop: 1
    property string mode: "all"           // all | app | desktop
    property string app: ""               // mode "app": whose windows; the others fade
    property url wallpaper: ""            // for the small desktops
    property real bar: 0                  // what the bar of the screen takes
    property Component picture            // draws a window; it gets `handle`
    property bool there: false            // from the first touch until everything is back in its place
    property bool covering: false         // the pictures are there: its panel comes with them
    property bool away: true              // the windows below are out of sight
    property bool revealed: false         // things may move
    property bool shown: false
    property real held: -1
    property int moving: 0
    signal picked(string address)
    signal desktopPicked(int id)
    signal desktopWanted()
    signal carriedTo(string address, int id)
    signal cover(bool yes)                // the windows below have to go out of sight, or come back; then `away` follows
    signal finished()                     // everything is back in its place
    signal grab()
    signal go(real goal, real speed)
    signal step(real dt)
    signal renew()

    readonly property var drawn: windows.filter(w => w.desktop === desktop).sort((a, b) => (a.depth || 0) - (b.depth || 0)) // the highest lies on top
    property var gone: ({})               // address: the desktop it was carried to
    readonly property var mine: windows.filter(w => w.desktop === desktop && !gone[w.address] && (mode !== "app" || !app || w.app === app))
    readonly property real above: mode === "all" ? bar + 134 : bar + 24
    readonly property var places: mode === "desktop" ? Spread.aside(mine, { x: 0, y: 0, w: width, h: height }, 14)
        : Spread.spread(mine, { x: 60, y: above, w: width - 120, h: height - above - 110 }, 34)
    property string over: ""

    // Fingers are down: it gets ready. Opened by a key it does the same in one go.
    function begin() { there = true }
    function hold(amount) {
        begin()
        freeze()
        if (held < 0) { grab(); lead.jump(0); lead.goal = revealed ? 1 : 0 }
        held = Math.max(0, Math.min(1.06, amount))
    }
    function open(speed) { begin(); freeze(); shown = true; let_(1, speed || 0) }
    function close(speed) { shown = false; let_(0, speed || 0) }
    function let_(goal, speed) {
        if (revealed) go(goal, speed)
        else waiting = { goal: goal, speed: speed }
        held = -1
        if (!goal) again.restart()
        else settle()
    }
    property var waiting: null
    // The app that gets the keyboard back looks different again; the picture has to show that before it goes.
    Timer { id: again; interval: 60; onTriggered: if (mission.there && !mission.shown) mission.renew() }

    // Fingers do not wait for the pictures, so the windows are behind them when they come into sight, and catch up.
    Body { id: lead; size: 300; fine: 0.002; Component.onCompleted: jump(1) }
    function led(from) { return from + (held - from) * lead.value }

    property int lacking: 0               // pictures that are not there yet
    readonly property bool ready: there && width > 0 && lacking === 0
    onThereChanged: {
        if (there) return void lead.jump(revealed ? lead.value : 0)
        melt.stop()
        solid = 1
        covering = revealed = false
        waiting = null
        gone = ({})
        finished()
    }
    // What never comes is not waited for.
    FrameAnimation { running: mission.there && !mission.covering; onTriggered: if (mission.ready || elapsedTime > 0.3) mission.covering = true }
    onReadyChanged: if (ready) covering = true
    onCoveringChanged: if (covering) { cover(true); late.restart(); reveal() }
    Timer { id: late; interval: 600; onTriggered: mission.reveal(true) } // nobody answered
    onAwayChanged: if (away) reveal(); else if (landing) Qt.callLater(end)
    // The panel draws its first picture. What moves takes its first step right after that, and not a tick later.
    function laid() {
        if (!covering || revealed || !there) return
        reveal(true)
        Qt.callLater(first)
    }
    function first() { step(Beats.one()) }
    onStep: dt => { for (const body of [lead, veil]) if (body.moving) body.step(dt) }
    function reveal(anyway) {
        if (revealed || !covering || !there || !(away || anyway)) return
        late.stop()
        revealed = true
        lead.goal = 1
        const next = waiting
        waiting = null
        if (next) go(next.goal, next.speed)
        settle()
    }

    // Everything lies where it was: the windows come back below the pictures, and then the pictures go.
    readonly property bool still: held < 0 && moving === 0 && !veil.moving
    property bool landing: false
    onStillChanged: settle()
    function settle() { Qt.callLater(land) }
    function land() {
        if (!there || !still || shown || waiting && covering || landing || melting) return
        if (!covering) return void (there = false)
        landing = true
        if (!away) return end()
        cover(false)
        lost.restart()
    }
    Timer { id: lost; interval: 150; onTriggered: mission.end() }
    function end() {
        if (!landing) return
        lost.stop()
        landing = false
        if (shown || held >= 0) return void (away ? 0 : cover(true)) // opened again in that moment
        if (away) there = false // nobody brought the windows back
        else melt.start()
    }
    readonly property alias melting: melt.running
    property real solid: 1
    NumberAnimation { id: melt; target: mission; property: "solid"; from: 1; to: 0; duration: 150; easing.type: Easing.InOutSine; onFinished: mission.there = false }
    function freeze() { if (!melt.running) return; melt.stop(); solid = 1; cover(true) } // opened again while it fades

    // Let go, a thing takes the speed of the fingers along, but never so much that it would go past its place.
    function let_go(body, at, goal, speed) {
        body.jump(at)
        body.goal = goal
        const most = Newton.springOf(body.size, body.material).omega * Math.abs(goal - at)
        body.kick(Math.max(-most, Math.min(most, speed)))
    }
    Body { id: veil; size: 300; fine: 0.002; Component.onCompleted: jump(0) }
    property real veiled: 0
    onGrab: veiled = veil.value
    onGo: (goal, speed) => { if (held >= 0) let_go(veil, Math.min(1, led(veiled)), goal, speed); else veil.goal = goal }
    readonly property real amount: !revealed ? 0 : held >= 0 ? Math.max(0, Math.min(1, led(veiled))) : veil.value

    TapHandler { enabled: mission.shown; onTapped: mission.close() }

    // Small enough to keep, and then it is there at once.
    Image { visible: false; source: mission.wallpaper; asynchronous: true; sourceSize: Qt.size(280, 180) }

    // ---- the desktops -------------------------------------------------------------------------
    Item {
        id: strip
        visible: mission.there && mission.mode === "all"
        width: parent.width
        height: mission.above - 26
        opacity: Math.max(0, Math.min(1, mission.amount * 1.6 - 0.4))
        transform: Translate { y: -40 * (1 - mission.amount) } // out from under the bar
        Row {
            id: chips
            anchors.horizontalCenter: parent.horizontalCenter
            y: mission.bar + 4
            spacing: 22
            Repeater {
                id: all
                model: mission.desktops
                Column {
                    id: chip
                    required property var modelData
                    readonly property bool now: modelData.id === mission.desktop
                    readonly property real part: view.width / mission.width
                    spacing: 6
                    Item {
                        id: view
                        height: 82
                        width: height * mission.width / Math.max(1, mission.height)
                        Body { id: catches; size: 80; material: Newton.RUBBER; fine: 0.001; goal: mission.target === chip.modelData.id ? 0.08 : 0 }
                        scale: 1 + catches.value
                        Image { id: small; anchors.fill: parent; source: mission.wallpaper; fillMode: Image.PreserveAspectCrop; asynchronous: true; sourceSize: Qt.size(280, 180) }
                        Repeater {
                            model: mission.windows.filter(w => (mission.gone[w.address] || w.desktop) === chip.modelData.id).reverse()
                            Rectangle {
                                required property var modelData
                                x: modelData.x * chip.part
                                y: modelData.y * chip.part
                                width: Math.max(6, modelData.w * chip.part)
                                height: Math.max(5, modelData.h * chip.part)
                                radius: 2.5
                                color: mission.look.dark ? "#2c2c2e" : "#f4f4f6"
                                border { width: 0.5; color: mission.look.line }
                                AppIcon { anchors.centerIn: parent; width: Math.min(24, parent.width * 0.7, parent.height * 0.8); height: width; source: parent.modelData.source; plate: parent.modelData.plate; dark: mission.look.dark; sharp: 48 }
                            }
                        }
                        Rectangle { anchors { fill: parent; margins: -3 } color: "transparent"; radius: Corner.around(4, 3); border { width: 3; color: chip.now ? mission.look.accent : mission.target === chip.modelData.id ? "#ffffff" : "transparent" } }
                        TapHandler { onTapped: { mission.desktopPicked(chip.modelData.id); mission.close() } }
                    }
                    Caption { anchors.horizontalCenter: parent.horizontalCenter; look: mission.look; text: chip.modelData.name; words.font { pixelSize: 12; weight: chip.now ? Font.DemiBold : Font.Medium } }
                }
            }
        }
        Rectangle {
            anchors { right: parent.right; rightMargin: 26; verticalCenter: chips.verticalCenter; verticalCenterOffset: -9 }
            width: 40
            height: 40
            radius: 20
            color: mission.look.dark ? Qt.rgba(0.1, 0.1, 0.11, plus.hovered ? 0.85 : 0.66) : Qt.rgba(1, 1, 1, plus.hovered ? 0.95 : 0.78) // as Caption
            Glyph { anchors.centerIn: parent; name: "plus"; size: 20; color: mission.look.text }
            HoverHandler { id: plus }
            TapHandler { onTapped: mission.desktopWanted() }
            Accessible.role: Accessible.Button
            Accessible.name: "New desktop"
        }
    }
    property int target: -1               // the desktop a carried window would go to
    function desktopAt(x, y) {
        if (y > strip.height) return -1
        for (let i = 0; i < mission.desktops.length; ++i) {
            const c = all.itemAt(i), p = c.mapFromItem(mission, x, y)
            if (p.x >= -11 && p.x <= c.width + 11) return mission.desktops[i].id
        }
        return -1
    }

    // ---- the windows ------------------------------------------------------------------------
    Repeater {
        model: mission.drawn
        Item {
            id: win
            required property var modelData
            required property int index
            readonly property var place: mission.places[modelData.address] || ({ x: modelData.x, y: modelData.y, w: modelData.w, h: modelData.h })
            readonly property real t: !mission.revealed ? 0 : mission.held >= 0 ? mission.led(from) : move.value
            property real from: 0         // where it was when the fingers came
            readonly property bool part: mission.mode !== "app" || !mission.app || modelData.app === mission.app
            readonly property bool lit: mission.over === modelData.address && !carry.active && mission.shown && mission.held < 0
            property bool counted: false

            Body { id: move; size: Math.sqrt(win.modelData.w * win.modelData.h) * 0.4; fine: 0.0006; Component.onCompleted: jump(mission.shown ? 1 : 0); onMovingChanged: win.count() }
            Body { id: toX; size: move.size; goal: win.place.x }
            Body { id: toY; size: move.size; goal: win.place.y }
            Body { id: toW; size: move.size; goal: win.place.w }
            function count() { if (move.moving !== counted) { counted = move.moving; mission.moving += counted ? 1 : -1 } }
            Component.onDestruction: { if (counted) mission.moving -= 1; if (!came) mission.lacking -= 1 }
            property bool came: false
            Component.onCompleted: { mission.lacking += 1; come() }
            function come() { if (!came && live.loaded) { came = true; mission.lacking -= 1 } }
            Connections {
                target: mission
                function onGrab() { win.from = move.value }
                function onGo(goal, speed) { if (mission.held >= 0) mission.let_go(move, win.t, goal, speed); else move.goal = goal }
                function onStep(dt) { if (move.moving) move.step(dt) }
                function onRenew() { live.renew() }
            }

            // Let go anywhere, it flies back on a spring with the speed of the hand; carried, it hangs from the pointer.
            Body { id: backX; size: 220; material: Newton.GEL }
            Body { id: backY; size: 220; material: Newton.GEL }
            Body { id: lessen; size: 200; fine: 0.002; goal: carry.active ? Math.min(1, 190 / width) : 1; readonly property real width: win.place.w }
            readonly property real dx: carry.active ? carry.activeTranslation.x : backX.value
            readonly property real dy: carry.active ? carry.activeTranslation.y : backY.value

            visible: mission.covering && !mission.gone[modelData.address] && opacity > 0
            opacity: 1 - (1 - shows.value) * Math.max(0, Math.min(1, 2 * t))
            Body { id: shows; size: 100; fine: 0.002; goal: win.part ? 1 : 0 }
            z: carry.active || backX.moving ? 1000 : index
            x: modelData.x + (toX.value - modelData.x) * t + dx
            y: modelData.y + (toY.value - modelData.y) * t + dy
            width: modelData.w + (toW.value - modelData.w) * t
            height: width * modelData.h / modelData.w
            scale: lessen.value * (1 + 0.012 * light.value)
            transformOrigin: Item.Center
            Body { id: light; size: 100; fine: 0.01; goal: win.lit ? 1 : 0 }

            WindowPicture {
                id: live
                anchors.fill: parent
                opacity: mission.solid
                layer.enabled: mission.melting // as one picture, or the paper below it would be seen through its letters
                alone: !mission.melting
                onLoadedChanged: win.come()
                look: mission.look
                picture: mission.picture
                handle: win.modelData.handle
                wide: win.modelData.w
                high: win.modelData.h
                edge: win.modelData.edge
                title: win.modelData.title
                active: win.modelData.active
                full: win.modelData.full
                chosen: mission.mode === "desktop" ? 0 : light.value
            }
            Column {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: -26 }
                visible: mission.mode !== "desktop" && win.part
                opacity: carry.active ? 0 : Math.max(0, win.t * 2 - 1)
                spacing: 2
                AppIcon { anchors.horizontalCenter: parent.horizontalCenter; width: 46; height: 46; source: win.modelData.source; plate: win.modelData.plate; dark: mission.look.dark; sharp: 92 }
                Caption {
                    anchors.horizontalCenter: parent.horizontalCenter
                    look: mission.look
                    most: Math.max(120, win.width)
                    opacity: win.lit ? 1 : 0
                    text: win.modelData.title
                }
            }
            HoverHandler { enabled: win.part; onHoveredChanged: if (hovered) mission.over = win.modelData.address; else if (mission.over === win.modelData.address) mission.over = "" }
            TapHandler { enabled: mission.shown && win.part; onTapped: { win.z = 999; mission.picked(win.modelData.address); mission.close() } }
            DragHandler {
                id: carry
                target: null
                enabled: mission.mode === "all" && mission.shown
                onCentroidChanged: if (active) mission.target = mission.desktopAt(centroid.scenePosition.x, centroid.scenePosition.y)
                onActiveChanged: {
                    if (active) return
                    const to = mission.target
                    mission.target = -1
                    if (to > 0 && to !== mission.desktop) {
                        mission.gone = Object.assign({}, mission.gone, { [win.modelData.address]: to })
                        return mission.carriedTo(win.modelData.address, to)
                    }
                    backX.jump(activeTranslation.x)
                    backY.jump(activeTranslation.y)
                    backX.goal = backY.goal = 0
                    backX.kick(centroid.velocity.x)
                    backY.kick(centroid.velocity.y)
                }
            }
        }
    }
    Caption {
        anchors.centerIn: parent
        visible: mission.there && mission.mine.length === 0 && mission.mode !== "desktop"
        opacity: mission.amount
        look: mission.look
        text: "No open windows"
        words.font { pixelSize: 20; weight: Font.DemiBold }
    }
}
