import QtQuick
import QtQuick.Window
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Shape.js" as Shape

// A window that records. While the screen is recorded, only its bar is left, in a place that is not in the picture; if
// there is none, it goes into the Dock, and ⌃⌘Esc or the island ends the recording.
AppWindow {
    id: window
    readonly property var recorder: photon.recorder
    property alias studio: studio
    property bool aside: false
    readonly property bool runs: ["counting", "recording", "paused", "finishing"].includes(recorder.state)
    readonly property var sizes: ({ film: [860, 520], sound: [540, 380], screen: [640, 540] })
    width: sizes.screen[0]
    height: sizes.screen[1]
    minimumWidth: aside ? 260 : 480
    minimumHeight: aside ? Corner.BAR : 340
    glass: recorder.kind !== "film" && !look.solid && visibility !== Window.FullScreen
    look: Look { dark: desk.dark || window.recorder.kind === "film"; accent: desk.accent; solid: desk.solid }
    title: heading + " – Photon"
    frame.sideShown: false
    heading: aside ? studio.timer : recorder.kind === "film" ? "New Film" : recorder.kind === "sound" ? "New Sound" : "New Screen Recording"
    subtitle: !aside ? "" : recorder.state === "counting" ? "Begins in " + recorder.count : recorder.state === "paused" ? "Paused" : recorder.state === "finishing" ? "Is put together" : photon.size(recorder.bytes)
    tools: RecordTools { visible: window.aside; look: window.frame.barLook; recorder: window.recorder }

    function minimize() { desk.minimize() }
    function form(kind) {
        const s = sizes[kind] || sizes.film
        photon.desktop.resize(window, s[0], s[1])
    }
    function start(kind) { form(kind); recorder.prepare(kind); studio.forceActiveFocus() }
    // What is filmed, on the desktop.
    function target() {
        const s = recorder.shot, d = photon.desktop
        if (s.what === "region") return { x: s.region.x, y: s.region.y, wide: s.region.width, high: s.region.height }
        if (s.what === "window") return d.windows.find(w => w.address === s.address) || null
        return d.screens.find(o => o.name === s.output) || d.screens.find(o => o.active) || null
    }
    function goAway() {
        const wide = 300, high = Corner.BAR, all = target(), spot = all ? Shape.aside(all, photon.desktop.screens, wide, high) : null
        if (spot) { aside = true; photon.desktop.resize(window, wide, high); photon.desktop.place(window, spot.x, spot.y); photon.desktop.pin(window, true) }
        else away.start()
    }
    function comeBack() { away.stop(); if (aside) { aside = false; photon.desktop.pin(window, false); form(recorder.kind) } }
    Timer { id: away; interval: Math.max(1, (window.recorder.count - 1) * 1000); onTriggered: { window.hides = true; desk.minimize() } } // the countdown can be seen until its last second
    property bool hides: false
    property var others: null             // the size of a window that plays: this one must not change what is remembered
    property string was: ""
    Connections {
        target: window.recorder
        function onStateChanged() {
            const now = window.recorder.state, before = window.was
            window.was = now
            if (now === before) return
            if (window.recorder.kind === "screen" && before === "ready" && (now === "counting" || now === "recording")) window.goAway()
            if (now === "ready" && before !== "" && before !== "ready") window.comeBack()
            if (now === "" && window.recorder.trouble !== "") window.failed(window.recorder.trouble) // nothing came of it
        }
    }
    function failed(why) { comeBack(); recorder.prepare(recorder.kind); studio.note = why; raise(); requestActivate() }

    Studio { id: studio; anchors.fill: parent; focus: true; look: window.look; frame: window.frame; app: photon; win: window; small: window.aside }
    // The user in a corner of the screen: a window of its own, so that it is in the picture like all others.
    Loader { active: studio.face && window.recorder.kind === "screen"; sourceComponent: Bubble { look: window.look } }

    onClosing: close => {                 // nothing is lost: a recording that runs is ended and kept
        if (["recording", "paused"].includes(recorder.state)) { close.accepted = false; recorder.finish() }
        else if (recorder.state === "finishing") close.accepted = false
        else if (recorder.state === "counting") { close.accepted = false; recorder.giveUp() }
        else { recorder.close(); desk.remember("window", others) }
    }
    Component.onCompleted: { others = desk.remembered("window", null); desk.offer(window, () => JSON.stringify(studio.menus), id => studio.run(id)) }
}
