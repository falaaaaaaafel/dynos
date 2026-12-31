pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Shapes
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look"

// The edited film as a strip: its pieces one after the other with their pictures and their sound, the yellow handles of the one
// that is chosen, and below them what lies on the film.
Item {
    id: strip
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var cutter: player.cutter
    readonly property var pieces: cutter.film.pieces || []
    readonly property real length: Math.max(0.04, cutter.film.length || 0)
    property real zoom: 1                 // 1: all of it fits
    readonly property real pace: (view.width - 2 * view.leftMargin) * zoom / length // pixels per second
    readonly property int high: 54
    readonly property bool titles: (cutter.film.titles || []).length > 0
    readonly property bool patches: (cutter.film.patches || []).length > 0
    readonly property color yellow: "#ffcc00"
    implicitHeight: 16 + high + (titles ? 22 : 0) + (patches ? 22 : 0) + 6

    component Wedge: Shape {              // how a fade begins: dark above its line
        id: wedge
        preferredRendererType: Shape.CurveRenderer
        ShapePath { strokeColor: "transparent"; fillColor: Qt.rgba(0, 0, 0, 0.62); startX: 0; startY: 0; PathLine { x: wedge.width; y: 0 } PathLine { x: 0; y: wedge.height } }
        ShapePath { strokeColor: "#ffffff"; strokeWidth: 1.2; fillColor: "transparent"; startX: 0; startY: wedge.height; PathLine { x: wedge.width; y: 0 } }
    }

    function see(t) {                     // keeps a time in sight
        const x = t * pace
        if (x < view.contentX || x > view.contentX + view.width - 2 * view.leftMargin) roll.glideTo(x - view.width / 3)
    }
    onZoomChanged: center.restart()
    Timer { id: center; interval: 0; onTriggered: view.contentX = Math.max(-view.leftMargin, Math.min(view.contentWidth + view.rightMargin - view.width, strip.player.at * strip.pace - view.width / 2)) }
    Connections { target: strip.player; function onJumped(to) { strip.see(to) } }

    Flickable {
        id: view
        anchors.fill: parent
        leftMargin: 14
        rightMargin: 14
        contentWidth: strip.length * strip.pace
        contentHeight: height
        clip: true

        Item {                            // the ruler: here one goes through the film
            id: ruler
            width: view.contentWidth
            height: 16
            // Steps that people count in, far enough from each other to be read.
            readonly property real step: [0.1, 0.5, 1, 2, 5, 10, 15, 30, 60, 120, 300, 600, 1800, 3600].find(s => s * strip.pace >= 56) || 7200
            readonly property int first: Math.max(0, Math.floor(view.contentX / (step * strip.pace)))
            Repeater {
                model: Math.min(Math.ceil(view.width / (ruler.step * strip.pace)) + 2, Math.floor(strip.length / ruler.step) + 1 - ruler.first)
                Text { required property int index; readonly property real time: (ruler.first + index) * ruler.step; x: time * strip.pace + 3; y: 0; visible: x + width < ruler.width; text: photon.clock(time, ruler.step < 1 ? 1 : 0); color: strip.look.quiet; font { family: strip.look.font; pixelSize: 9; features: ({ tnum: 1 }) } Rectangle { x: -3; y: 3; width: 1; height: 8; color: strip.look.line } }
            }
            MouseArea { anchors { fill: parent; leftMargin: -14; rightMargin: -14 } preventStealing: true; function go(x, exact) { strip.player.go(Math.max(0, Math.min(strip.length, (x - 14) / strip.pace)), exact) } onPressed: m => go(m.x, false); onPositionChanged: m => go(m.x, false); onReleased: m => go(m.x, true) }
        }

        Repeater {
            id: clips
            model: strip.pieces.length
            Item {
                id: clip
                required property int index
                readonly property var piece: strip.pieces[index] || ({ start: 0, length: 0, source: "", from: 0, speed: 1, volume: 1, fadeIn: 0, fadeOut: 0 })
                readonly property bool chosen: strip.cutter.chosen === index
                property real carried: 0
                x: piece.start * strip.pace + carried
                y: ruler.height
                z: carry.active ? 3 : 0
                width: Math.max(2, piece.length * strip.pace)
                height: strip.high
                opacity: carry.active ? 0.8 : 1
                Accessible.role: Accessible.Button
                Accessible.name: "Clip " + (index + 1)
                Rectangle {
                    anchors { fill: parent; rightMargin: clip.index < strip.pieces.length - 1 ? 1.5 : 0 }
                    radius: 6
                    color: strip.look.dark ? "#3a3a3d" : "#d9d9de"
                    clip: true
                    Item {                // only the pictures that are in sight
                        id: reel
                        visible: strip.player.film
                        anchors.fill: parent
                        clip: true
                        readonly property size natural: strip.player.natural
                        readonly property real wide: Math.max(24, Math.min(140, strip.high * (natural.height > 0 ? natural.width / natural.height : 1.78)))
                        readonly property int first: Math.max(0, Math.floor((view.contentX - clip.x) / wide))
                        Repeater {
                            model: !strip.player.film || !strip.theatre.editing ? 0 : Math.max(0, Math.min(Math.ceil(view.width / reel.wide) + 1, Math.ceil(clip.width / reel.wide) - reel.first))
                            Image {
                                required property int index
                                readonly property int place: reel.first + index
                                x: place * reel.wide
                                width: reel.wide
                                height: strip.high
                                fillMode: Image.PreserveAspectCrop
                                asynchronous: true
                                retainWhileLoading: true
                                source: photon.still(clip.piece.source, Math.min(clip.piece.to - 0.05, clip.piece.from + (place + 0.5) * reel.wide / strip.pace * clip.piece.speed), 108)
                            }
                        }
                    }
                    LoudnessCurve {
                        visible: strip.theatre.loudness.ready && clip.piece.source === strip.theatre.loudness.path && !strip.cutter.film.silent
                        anchors { left: parent.left; right: parent.right; bottom: parent.bottom }
                        height: strip.player.film ? 16 : parent.height
                        loudness: strip.theatre.loudness
                        from: clip.piece.from
                        to: clip.piece.to || 0
                        colour: strip.player.film ? Qt.rgba(1, 1, 1, 0.75) : strip.look.text
                        opacity: Math.min(1, clip.piece.volume)
                    }
                    Wedge { visible: clip.piece.fadeIn > 0; width: clip.piece.fadeIn * strip.pace; height: parent.height }
                    Wedge { visible: clip.piece.fadeOut > 0; anchors.right: parent.right; width: clip.piece.fadeOut * strip.pace; height: parent.height; transform: Scale { origin.x: clip.piece.fadeOut * strip.pace / 2; xScale: -1 } }
                    Rectangle { visible: says.text !== "" && clip.width > 40; x: 14; y: 4; width: says.implicitWidth + 10; height: 15; radius: 7.5; color: Qt.rgba(0, 0, 0, 0.6); Text { id: says; anchors.centerIn: parent; text: [clip.piece.speed !== 1 ? Math.round(clip.piece.speed * 100) / 100 + "×" : "", clip.piece.volume === 0 ? "Silent" : clip.piece.volume !== 1 ? Math.round(clip.piece.volume * 100) + " %" : ""].filter(t => t).join("  "); color: "#ffffff"; font { family: strip.look.font; pixelSize: 9; weight: Font.DemiBold } } }
                }
                TapHandler {
                    acceptedButtons: Qt.LeftButton | Qt.RightButton
                    onTapped: (point, button) => {
                        strip.theatre.choose("clip", clip.index)
                        strip.player.go(clip.piece.start + point.position.x / strip.pace)
                        if (button === Qt.RightButton) { const p = clip.mapToItem(null, point.position.x, point.position.y); strip.theatre.popup(strip.theatre.onClip(), p.x, p.y, strip.theatre.run, true) }
                    }
                }
                DragHandler {             // it goes to where its middle is let go
                    id: carry
                    enabled: strip.pieces.length > 1 && strip.theatre.trimming === 0
                    target: null
                    yAxis.enabled: false
                    onActiveTranslationChanged: if (active) clip.carried = activeTranslation.x
                    onActiveChanged: {
                        if (active) { strip.theatre.choose("clip", clip.index); return }
                        const middle = (clip.x + clip.width / 2) / strip.pace
                        let to = 0
                        strip.pieces.forEach((p, i) => { if (i !== clip.index && p.start + p.length / 2 < middle) ++to })
                        clip.carried = 0
                        if (to !== clip.index) strip.cutter.move(clip.index, to)
                    }
                }
            }
        }

        Item {                            // the yellow handles
            id: handles
            readonly property int at: strip.cutter.chosen
            readonly property var piece: at >= 0 ? strip.pieces[at] || null : null
            property real from: 0         // of the file, while one is pulled
            property real to: 0
            property bool pulled: false
            readonly property real a: pulled ? from : piece ? piece.from : 0
            readonly property real b: pulled ? to : piece ? piece.to : 0
            visible: piece !== null
            x: piece ? (piece.start + (a - piece.from) / piece.speed) * strip.pace : 0
            y: ruler.height - 2
            z: 4
            width: piece ? Math.max(6, (b - a) / piece.speed * strip.pace) : 0
            height: strip.high + 4
            Rectangle { anchors { fill: parent; leftMargin: -10; rightMargin: -10 } radius: 7; color: "transparent"; border { width: 2.5; color: strip.yellow } }
            Repeater {
                model: 2
                Rectangle {
                    id: handle
                    readonly property string handleOf: index ? "end" : "start"
                    required property int index
                    x: index ? handles.width - 1 : -11
                    width: 12
                    height: handles.height
                    radius: 6
                    color: strip.yellow
                    activeFocusOnTab: true
                    Accessible.role: Accessible.Slider
                    Accessible.name: index ? "End of the clip" : "Start of the clip"
                    function put(t) {     // its place in the file, and what is seen there
                        const p = handles.piece, most = strip.theatre.lengthOf(p.source)
                        if (index) handles.to = Math.max(handles.from + 0.04 * p.speed, Math.min(most, t)); else handles.from = Math.max(0, Math.min(handles.to - 0.04 * p.speed, t))
                        const now = index ? handles.to : handles.from
                        if (now >= p.from && now <= p.to) strip.player.go(p.start + (now - p.from) / p.speed - (index ? 0.02 : 0), false)
                    }
                    function begin() { const p = handles.piece; handles.from = p.from; handles.to = p.to; handles.pulled = true; strip.player.play(false) }
                    function end() {
                        const p = handles.piece, a = handles.from, b = handles.to, at = handles.at
                        handles.pulled = false
                        if (p && (Math.abs(a - p.from) > 0.001 || Math.abs(b - p.to) > 0.001)) { strip.cutter.trim(at, a, b); strip.player.go(strip.cutter.startOf(at) + (index ? (b - a) / p.speed - 0.04 : 0)) }
                    }
                    function nudge(by) { begin(); put((index ? handles.to : handles.from) + by); end() }
                    Keys.onLeftPressed: nudge(-1 / Math.max(1, strip.player.rate || 10))
                    Keys.onRightPressed: nudge(1 / Math.max(1, strip.player.rate || 10))
                    Glyph { anchors.centerIn: parent; name: handle.index ? "chevron-right" : "chevron-left"; size: 11; line: 3.4; color: "#3a2f00" }
                    Rectangle { anchors { fill: parent; margins: -2 } visible: handle.activeFocus; radius: 7; color: "transparent"; border { width: 2; color: strip.look.accent } }
                    MouseArea {
                        anchors { fill: parent; margins: -3 }
                        preventStealing: true
                        cursorShape: Qt.SizeHorCursor
                        property real taken: 0
                        property real was: 0
                        onPressed: m => { handle.begin(); strip.theatre.trimming = 1; taken = mapToItem(ruler, m.x, 0).x; was = handle.index ? handles.to : handles.from }
                        onPositionChanged: m => { if (pressed) handle.put(was + (mapToItem(ruler, m.x, 0).x - taken) / strip.pace * handles.piece.speed) }
                        onReleased: { handle.end(); strip.theatre.trimming = 0 }
                        onCanceled: { handles.pulled = false; strip.theatre.trimming = 0 }
                    }
                }
            }
            Rectangle { visible: handles.pulled; anchors.horizontalCenter: parent.horizontalCenter; y: handles.height / 2 - 9; width: span.implicitWidth + 14; height: 18; radius: 9; color: Qt.rgba(0, 0, 0, 0.72); Text { id: span; anchors.centerIn: parent; text: handles.piece ? photon.clock((handles.b - handles.a) / handles.piece.speed, 2) : ""; color: "#ffffff"; font { family: strip.look.font; pixelSize: 11; features: ({ tnum: 1 }) } } }
        }

        Repeater {
            model: (strip.cutter.film.titles || []).length
            LaneBar {
                required property int index
                readonly property var title: strip.cutter.film.titles[index] || ({ from: 0, to: 0, text: "" })
                y: ruler.height + strip.high + 5
                look: strip.look; pace: strip.pace; length: strip.length; from: title.from; to: title.to; text: title.text; glyph: "type"
                chosen: strip.theatre.mark.kind === "title" && strip.theatre.mark.index === index
                onPicked: strip.theatre.choose("title", index)
                onBegun: strip.cutter.hold(true)
                onMoved: (a, b) => strip.cutter.setTitle(index, { from: a, to: b })
                onEnded: strip.cutter.hold(false)
            }
        }
        Repeater {
            model: (strip.cutter.film.patches || []).length
            LaneBar {
                required property int index
                readonly property var patch: strip.cutter.film.patches[index] || ({ from: 0, to: 0 })
                y: ruler.height + strip.high + 5 + (strip.titles ? 22 : 0)
                look: strip.look; pace: strip.pace; length: strip.length; from: patch.from; to: patch.to; text: "Blurred part"; glyph: "eye-off"
                chosen: strip.theatre.mark.kind === "patch" && strip.theatre.mark.index === index
                onPicked: strip.theatre.choose("patch", index)
                onBegun: strip.cutter.hold(true)
                onMoved: (a, b) => strip.cutter.setPatch(index, { from: a, to: b })
                onEnded: strip.cutter.hold(false)
            }
        }
        Rectangle {                       // now
            z: 5
            x: Math.round(strip.player.at * strip.pace) - 1
            width: 2
            height: view.height - 4
            radius: 1
            color: strip.look.red
            Rectangle { x: -3; width: 8; height: 8; radius: 4; color: strip.look.red }
        }
    }
    Scroller { id: roll; anchors.fill: view; view: view; sideways: true }
    WheelHandler {                        // with Command: nearer and further, around the pointer
        acceptedModifiers: Qt.ControlModifier
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        onWheel: e => strip.theatre.zoomStrip(Math.pow(2, e.angleDelta.y / 480))
    }
}
