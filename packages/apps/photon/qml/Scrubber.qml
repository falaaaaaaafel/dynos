pragma ComponentBehavior: Bound
import QtQuick
import Dynos.Photon 1.0
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Throw.js" as Throw

// Where the film is in time. The rail shows how loud it is, its chapters and cuts are notches. The playhead can be thrown:
// see Throw.js. While it is held or rolls, the film stands still and shows where it is.
Item {
    id: scrubber
    required property var look
    required property var player
    property var loudness: null           // Loudness; null: a plain rail
    property bool curved: true
    property bool tall: false
    property bool shows: true             // small pictures above it
    readonly property bool held: hand.pressed || roll !== null
    readonly property real length: Math.max(0.001, player.length)
    readonly property bool live: player.open && player.length <= 0 // no end is known
    readonly property bool waves: curved && loudness !== null && loudness.ready
    property var roll: null
    property var trail: []
    property bool went: false             // it played before it was taken
    property real told: 0

    implicitHeight: tall ? 96 : waves ? 28 : 20
    enabled: player.open && !live
    activeFocusOnTab: true
    Accessible.role: Accessible.Slider
    Accessible.name: "Position"

    function xOf(t) { return t / length * width }
    function timeOf(x) { return Math.max(0, Math.min(1, x / Math.max(1, width))) * length }
    readonly property var notches: {
        const film = player.cutter.active ? player.cutter.film.pieces.slice(1).map(p => p.start) : []
        return player.chapters.map(c => c.time).filter(t => t > 0.05).concat(film)
    }
    function put(x, exact) {
        const now = Date.now()
        if (!exact && now - told < 40) { later.x = x; later.restart(); return }
        told = now
        later.stop()
        player.go(timeOf(x), exact)
    }
    Timer { id: later; property real x: 0; interval: 45; onTriggered: scrubber.put(x, false) }
    function take(x) {
        if (roll === null) { went = player.playing; if (went) player.play(false) }
        roll = null
        trail = [{ t: Date.now(), x: x }]
        put(x, false)
    }
    function leave(x) {
        roll = Throw.start(x, Throw.speedOf(trail, Date.now()), notches.map(xOf), width)
        trail = []
        if (roll === null) rest(x)
    }
    function rest(x) {
        roll = null
        put(x, true)
        if (went) player.play(true)
        went = false
    }
    FrameAnimation {
        running: scrubber.roll !== null
        onTriggered: {
            const s = scrubber.roll
            if (s === null) return
            Throw.step(s, Math.min(frameTime, 0.05))
            head.at = s.x
            if (s.done) scrubber.rest(s.x); else scrubber.put(s.x, false)
        }
    }

    // ---- the rail
    Item {
        id: rail
        anchors.fill: parent
        clip: scrubber.waves
        LoudnessCurve { anchors.fill: parent; visible: scrubber.waves; loudness: scrubber.loudness; film: scrubber.player.cutter.active ? scrubber.player.cutter.film : ({}); colour: Qt.alpha(scrubber.look.text, 0.28); mirrored: true }
        Item {
            clip: true
            width: head.at
            height: parent.height
            visible: scrubber.waves
            LoudnessCurve { width: rail.width; height: rail.height; loudness: scrubber.loudness; film: scrubber.player.cutter.active ? scrubber.player.cutter.film : ({}); colour: scrubber.look.text; mirrored: true }
        }
        Rectangle { visible: !scrubber.waves; y: (parent.height - height) / 2; width: parent.width; height: 5; radius: 2.5; color: Qt.alpha(scrubber.look.text, 0.22) }
        Rectangle { visible: !scrubber.waves; y: (parent.height - height) / 2; width: head.at; height: 5; radius: 2.5; color: scrubber.look.text }
    }
    Repeater {                            // chapters and cuts
        model: scrubber.notches
        Rectangle { required property real modelData; x: Math.round(scrubber.xOf(modelData)) - 1; y: scrubber.height / 2 + (scrubber.waves ? scrubber.height / 2 - 4 : 4); width: 2; height: 4; radius: 1; color: Qt.alpha(scrubber.look.text, 0.6) }
    }
    Rectangle {                           // the part that is repeated
        readonly property real a: scrubber.player.a
        readonly property real b: scrubber.player.b
        visible: a >= 0 || b >= 0
        x: scrubber.xOf(Math.max(0, a))
        width: Math.max(2, scrubber.xOf(b >= 0 ? b : scrubber.length) - x)
        height: parent.height
        radius: 4
        color: Qt.alpha(scrubber.look.accent, 0.22)
        border { width: 1; color: scrubber.look.accent }
    }

    Rectangle {
        id: head
        property real at: 0
        Binding on at { when: !hand.pressed && scrubber.roll === null; value: Math.max(0, Math.min(scrubber.width, scrubber.xOf(scrubber.player.at))) }
        visible: !scrubber.live
        x: Math.round(at - width / 2)
        anchors.verticalCenter: parent.verticalCenter
        width: scrubber.waves ? 4 : 16 // a line over the curve, a knob on the rail
        height: scrubber.waves ? parent.height : 11
        radius: width / 2 < height / 2 ? width / 2 : height / 2
        color: "#ffffff"
        border { width: 0.5; color: Qt.rgba(0, 0, 0, 0.35) }
        scale: hand.pressed ? 1.12 : 1
        Behavior on scale { NumberAnimation { duration: 90 } }
    }
    Rectangle { anchors { fill: parent; margins: -3 } visible: scrubber.activeFocus; radius: Corner.free(height); color: "transparent"; border { width: 2; color: scrubber.look.accent } }
    Text { visible: scrubber.live; anchors.centerIn: parent; text: "Live"; color: scrubber.look.quiet; font { family: scrubber.look.font; pixelSize: 11; weight: Font.DemiBold } }

    MouseArea {
        id: hand
        anchors { fill: parent; topMargin: -4; bottomMargin: -4 }
        hoverEnabled: true
        preventStealing: true
        function within(x) { return Math.max(0, Math.min(scrubber.width, x)) }
        onPressed: m => { head.at = within(m.x); scrubber.take(head.at) }
        onPositionChanged: m => {
            if (!pressed) return
            head.at = within(m.x)
            scrubber.trail = scrubber.trail.filter(p => Date.now() - p.t < 140).concat([{ t: Date.now(), x: m.x }])
            scrubber.put(head.at, false)
        }
        onReleased: m => { head.at = within(m.x); scrubber.trail = scrubber.trail.concat([{ t: Date.now(), x: m.x }]); scrubber.leave(head.at) }
        onCanceled: scrubber.rest(head.at)
    }

    // ---- what is there, before one goes there
    Item {
        id: glance
        readonly property real x0: scrubber.held ? head.at : hand.mouseX
        readonly property real time: scrubber.timeOf(x0)
        readonly property real high: 86
        readonly property var chapter: { let c = null; for (const one of scrubber.player.chapters) if (one.time <= time + 0.01) c = one; return c }
        visible: (hand.containsMouse || scrubber.held) && scrubber.enabled
        z: 5
        width: Math.max(picture.visible ? picture.width + 6 : 0, words.implicitWidth + 16)
        height: (picture.visible ? picture.height + 6 : 0) + 20
        x: Math.max(-8, Math.min(scrubber.width + 8 - width, x0 - width / 2))
        y: -height - 12
        Pane { anchors.fill: parent; look: scrubber.look; radius: Math.min(9, Corner.free(height)); clear: 0.2; contrast: 7 }
        Image {
            id: picture
            readonly property size natural: scrubber.player.natural
            visible: scrubber.shows && scrubber.player.film && !scrubber.player.remote
            x: (parent.width - width) / 2
            y: 3
            height: glance.high
            width: natural.height > 0 ? Math.min(190, Math.round(glance.high * natural.width / natural.height)) : 150
            fillMode: Image.PreserveAspectCrop
            asynchronous: true
            retainWhileLoading: true
            cache: true
            source: {
                if (!visible || !glance.visible) return ""
                // The pictures lie on a grid of time, so that few have to be made.
                const cut = scrubber.player.cutter, grid = Math.max(0.5, scrubber.length / 240), t = Math.round(glance.time / grid) * grid
                const p = cut.active ? cut.film.pieces.filter(p => p.start <= t).pop() : null
                return photon.still(p ? p.source : scrubber.player.path, p ? p.from + (t - p.start) * p.speed : t, 172)
            }
        }
        Text { id: words; anchors { bottom: parent.bottom; bottomMargin: 3; horizontalCenter: parent.horizontalCenter } width: Math.min(implicitWidth, 220); elide: Text.ElideRight; textFormat: Text.PlainText; text: photon.clock(glance.time, scrubber.length < 60 ? 1 : 0) + (glance.chapter ? "  " + glance.chapter.title : ""); color: scrubber.look.text; font { family: scrubber.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
    }
}
