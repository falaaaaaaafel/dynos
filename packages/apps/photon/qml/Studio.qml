pragma ComponentBehavior: Bound
import QtQuick
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Menus.js" as Menus

// Where something new is recorded: a film with the camera, a sound, or the screen. `win`: the window around it.
FocusScope {
    id: studio
    required property var look
    required property var frame
    required property var app
    property var win: null
    property var store: desk
    readonly property var recorder: app.recorder
    readonly property var shot: recorder.shot
    readonly property string kind: recorder.kind
    readonly property bool busy: recorder.state === "recording" || recorder.state === "paused" || recorder.state === "finishing"
    readonly property bool counting: recorder.state === "counting"
    property bool small: false            // only the bar of the window is left
    readonly property string timer: {
        const s = recorder.seconds
        return app.clock(s)
    }
    property bool face: false             // the camera in a corner of the screen
    property string note: ""              // why the last one came to nothing

    function begin() { store.remember("shot", JSON.stringify({ microphone: shot.microphone, system: shot.system, countdown: shot.countdown, pointer: shot.pointer, high: shot.high, mirror: shot.mirror, lossless: shot.lossless })); note = ""; recorder.start() }
    function toggle() { if (recorder.state === "ready") begin(); else if (busy) recorder.finish(); else if (counting) recorder.giveUp() }
    function back() { if (menu.open) menu.end(); else if (counting) recorder.giveUp(); else if (!busy && win) win.close() }
    Keys.onSpacePressed: if (busy) recorder.pause(recorder.state === "recording"); else toggle()
    Keys.onReturnPressed: toggle()
    Keys.onEscapePressed: back()
    // Its menus are short, and their keys are those of the other windows.
    readonly property var menus: [
        { title: "File", items: [{ id: "record:film", label: "New Movie Recording", key: "⇧⌘N", off: runs || undefined }, { id: "record:sound", label: "New Audio Recording", key: "⌃⌥⌘N", off: runs || undefined }, { id: "record:screen", label: "New Screen Recording", key: "⌃⌘N", off: runs || undefined }, { line: true }, { id: "close", label: "Close", key: "⌘W" }] },
        { title: "Recording", items: [{ id: "record", label: busy ? "Stop Recording" : counting ? "Cancel" : "Start Recording", key: "↩" }, { id: "pause", label: recorder.state === "paused" ? "Go On" : "Pause", key: "Space", off: recorder.state !== "recording" && recorder.state !== "paused" || undefined }, { line: true }, { id: "system", label: "Sound of the Computer", checked: shot.system === true, off: runs || undefined }, { id: "mirror", label: "Mirror the Film", checked: shot.mirror === true, off: runs || kind !== "film" || undefined }] },
        { title: "Window", items: [{ id: "minimize", label: "Minimize", key: "⌘M" }] }
    ]
    readonly property bool runs: busy || counting
    function run(id) {
        if (id.startsWith("record:")) { if (!runs) win.start(id.slice(7)) }
        else if (id === "record") toggle()
        else if (id === "pause") { if (recorder.state === "recording" || recorder.state === "paused") recorder.pause(recorder.state === "recording") }
        else if (id === "system" || id === "mirror") recorder.set(id, !shot[id])
        else if (id === "close") win.close()
        else if (id === "minimize") win.minimize()
    }
    Keys.onPressed: e => { const i = Menus.find(menus, Menus.pressed(e)); if (i) { e.accepted = true; if (!i.off) run(i.id) } }
    function popup(items, item, then) {
        const p = over.mapFromItem(item, 0, 0)
        menu.items = items; menu.chosenBy = then; menu.at = Qt.point(p.x, p.y); menu.open = true
    }
    function named(list, id, none) { const d = list.find(d => d.id === id); return d ? d.name : none }
    function microphones() { return [{ id: "-", label: "No Microphone", checked: shot.microphone === "" }].concat(recorder.microphones.length ? [{ line: true }] : [], recorder.microphones.map(m => ({ id: m.id, label: m.name, checked: shot.microphone === m.id }))) }
    function counts() { return [[0, "At Once"], [3, "After 3 Seconds"], [5, "After 5 Seconds"], [10, "After 10 Seconds"]] }
    function pickCount(item) { popup(counts().map(c => ({ id: String(c[0]), label: c[1], checked: shot.countdown === c[0] })), item, id => recorder.set("countdown", Number(id))) }
    function pickSound(item) { popup(microphones().concat([{ line: true }, { id: "+", label: "Sound of the Computer", checked: shot.system === true }]), item, id => { if (id === "+") recorder.set("system", !shot.system); else recorder.set("microphone", id === "-" ? "" : id) }) }

    // ---- with the camera
    Rectangle { anchors.fill: parent; color: "#000000"; visible: studio.kind === "film" }
    CameraView { anchors.fill: parent; visible: studio.kind === "film" && studio.recorder.seen; recorder: studio.recorder; mirrored: true }
    V.Ring { visible: studio.kind === "film" && !studio.recorder.seen && studio.recorder.trouble === "" && !studio.busy; anchors.centerIn: parent; width: 26; height: 26; ink: studio.look.text; share: -1 }

    // ---- only sound
    Item {
        visible: studio.kind === "sound"
        anchors { fill: parent; topMargin: Corner.BAR; bottomMargin: pane.height + 26; leftMargin: Corner.PAD; rightMargin: Corner.PAD }
        Text { id: big; anchors.horizontalCenter: parent.horizontalCenter; y: 4; text: studio.timer; color: studio.look.text; font { family: studio.look.font; pixelSize: 44; weight: Font.Light; features: ({ tnum: 1 }) } }
        PastLevels { anchors { left: parent.left; right: parent.right; top: big.bottom; topMargin: 10; bottom: level.top; bottomMargin: 14 } recorder: studio.recorder; colour: studio.recorder.state === "recording" ? studio.look.red : studio.look.quiet }
        Meter { id: level; anchors { left: parent.left; right: parent.right; bottom: parent.bottom } look: studio.look; recorder: studio.recorder }
    }

    // ---- the screen
    Flickable {
        id: page
        visible: studio.kind === "screen" && !studio.small
        anchors { fill: parent; bottomMargin: pane.height + 14 }
        topMargin: Corner.BAR
        contentHeight: choices.height + Corner.PAD
        clip: true
        Column {
            id: choices
            x: Corner.PAD
            width: page.width - 2 * Corner.PAD
            topPadding: Corner.PAD
            spacing: 16
            Row {
                id: areas
                width: parent.width
                spacing: 12
                Repeater {
                    model: [["screen", "monitor", "Whole Screen"], ["window", "app-window", "Window"], ["region", "crop", "Part of the Screen"]]
                    Rectangle {
                        id: area
                        required property var modelData
                        readonly property bool on: studio.shot.what === modelData[0]
                        width: (areas.width - 24) / 3
                        height: 112
                        radius: Corner.free(height)
                        color: on ? Qt.alpha(studio.look.accent, 0.16) : over1.hovered ? Qt.tint(studio.look.hover, studio.look.hover) : studio.look.hover
                        border { width: on || activeFocus ? 2 : 0; color: studio.look.accent }
                        activeFocusOnTab: true
                        opacity: enabled ? 1 : 0.4
                        enabled: modelData[0] !== "window" || studio.recorder.windowRecorder
                        Accessible.role: Accessible.RadioButton
                        Accessible.name: modelData[2]
                        function take() { if (modelData[0] === "screen") studio.recorder.set("what", "screen"); else studio.recorder.choose(modelData[0]) }
                        Keys.onSpacePressed: take()
                        Glyph { x: 16; y: 18; name: area.modelData[1]; size: 26; line: 1.5; color: studio.look.text }
                        Text { x: 16; y: 60; width: parent.width - 28; elide: Text.ElideRight; text: area.modelData[2]; color: studio.look.text; font { family: studio.look.font; pixelSize: 13; weight: Font.Medium } }
                        Text {
                            x: 16; y: 79; width: parent.width - 28; elide: Text.ElideRight; color: studio.look.quiet; font { family: studio.look.font; pixelSize: 11 }
                            textFormat: Text.PlainText
                            text: {
                                const s = studio.shot, r = s.region, w = studio.app.desktop.windows.find(w => w.address === s.address)
                                return area.modelData[0] === "screen" ? (screens.count > 1 ? "Choose below" : "Everything you see") : area.modelData[0] === "region" ? (area.on && r ? r.width + " × " + r.height : "Draw a frame") : area.on && w ? w.title : area.enabled ? "Click on one" : "Not possible here"
                            }
                        }
                        HoverHandler { id: over1 }
                        TapHandler { onTapped: area.take() }
                    }
                }
            }
            Flow {
                visible: studio.shot.what === "screen" && screens.count > 1
                width: parent.width
                spacing: 8
                Repeater {
                    id: screens
                    model: studio.app.desktop.screens
                    GlassButton { required property var modelData; look: studio.look; flat: true; glyph: "monitor"; text: modelData.title; on: studio.shot.output === modelData.name || !studio.shot.output && modelData.active; onClicked: studio.recorder.set("output", modelData.name) }
                }
            }
            Column {
                width: parent.width
                spacing: 8
                Choice { id: mics; width: parent.width; lead: 96; look: studio.look; label: "Microphone"; shown: studio.shot.microphone === "" ? "None" : studio.named(studio.recorder.microphones, studio.shot.microphone, "None"); onOpened: studio.popup(studio.microphones(), mics, id => studio.recorder.set("microphone", id === "-" ? "" : id)) }
                Choice { id: when; width: parent.width; lead: 96; look: studio.look; label: "Begins"; shown: studio.counts().find(c => c[0] === studio.shot.countdown)[1]; onOpened: studio.pickCount(when) }
                Meter { x: 96; width: parent.width - 96; visible: studio.shot.microphone !== "" || studio.shot.system === true; look: studio.look; recorder: studio.recorder }
                V.Check { x: 96; width: parent.width - 96; look: studio.look; text: "Sound of the computer"; on: studio.shot.system === true; onToggled: on => studio.recorder.set("system", on) }
                V.Check { x: 96; width: parent.width - 96; look: studio.look; text: "Pointer"; enabled: studio.recorder.windowRecorder; on: studio.shot.pointer === true; onToggled: on => studio.recorder.set("pointer", on) }
                V.Check { x: 96; width: parent.width - 96; look: studio.look; text: "Yourself, in a corner of the screen"; enabled: studio.recorder.cameras.length > 0; on: studio.face; onToggled: on => studio.face = on }
            }
        }
    }
    Scroller { anchors.fill: page; view: page; visible: page.visible }

    Item {                                // what counts down, and what is wrong
        anchors.fill: parent
        visible: !studio.small
        Rectangle {
            visible: studio.counting && studio.recorder.count > 0
            anchors.centerIn: parent
            width: 132
            height: 132
            radius: 66
            color: Qt.rgba(0, 0, 0, 0.55)
            Text { anchors.centerIn: parent; text: studio.recorder.count; color: "#ffffff"; font { family: studio.look.font; pixelSize: 72; weight: Font.Light; features: ({ tnum: 1 }) } }
        }
        Text { visible: text !== ""; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: pane.height + (studio.kind === "sound" ? 76 : 26) } width: Math.min(implicitWidth, parent.width - 60); horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: studio.recorder.trouble || studio.note; color: studio.kind === "film" ? "#ffffff" : studio.look.red; font { family: studio.look.font; pixelSize: 13 } }
    }

    BarFade { frame: studio.frame; glass: studio.small; film: studio.kind === "film" }
    GlassGround { id: below; of: studio.frame.sheetLook.ground.of; live: pane.visible; area: Qt.rect(0, Math.max(0, over.height - 130), over.width, Math.min(130, over.height)) }
    Look { id: lowLook; dark: studio.look.dark; accent: studio.look.accent; solid: studio.look.solid; ground: below }
    Item {
        id: over
        parent: studio.frame
        anchors.fill: parent
        z: 10
        Binding { target: studio.frame; property: "sheets"; value: menu.there }
        Item {
            id: pane
            visible: !studio.small
            width: Math.min(460, over.width - 28)
            height: 64
            x: Math.round((over.width - width) / 2)
            y: over.height - height - 16
            Pane { anchors.fill: parent; visible: studio.kind !== "screen"; look: lowLook; radius: height / 2; clear: 0.5 } // the one button there stands by itself
            component Key: GlassButton { look: lowLook; flat: true; width: 36; height: 36; anchors.verticalCenter: parent.verticalCenter }
            Row {
                x: 14
                height: parent.height
                spacing: 2
                Key { id: eyes; visible: studio.kind === "film"; enabled: !studio.busy && !studio.counting; glyph: "camera"; hint: "Camera"; onClicked: studio.popup(studio.recorder.cameras.map(c => ({ id: c.id, label: c.name, checked: c.id === studio.shot.camera })).concat([{ line: true }, { id: "h720", label: "720p", checked: studio.shot.high === 720 }, { id: "h1080", label: "1080p", checked: studio.shot.high === 1080 }, { line: true }, { id: "mirror", label: "Film Is Mirrored Too", checked: studio.shot.mirror === true }]), eyes, id => { if (id === "mirror") studio.recorder.set("mirror", !studio.shot.mirror); else if (id[0] === "h") studio.recorder.set("high", Number(id.slice(1))); else studio.recorder.set("camera", id) }) }
                Key { id: ears; visible: studio.kind !== "screen"; enabled: !studio.busy && !studio.counting; glyph: studio.shot.microphone === "" && !studio.shot.system ? "mic-off" : "mic"; hint: "Microphone"; onClicked: studio.pickSound(ears) }
                Key { id: clock; visible: studio.kind !== "screen"; enabled: !studio.busy && !studio.counting; glyph: "clock"; hint: "Countdown"; onClicked: studio.pickCount(clock) }
                Key { visible: studio.kind === "sound"; enabled: !studio.busy && !studio.counting; width: implicitWidth; text: studio.shot.lossless ? "FLAC" : "AAC"; hint: "Quality"; onClicked: studio.recorder.set("lossless", !studio.shot.lossless) }
            }
            RecordKey { anchors.centerIn: parent; look: lowLook; recorder: studio.recorder; onClicked: studio.toggle() }
            Row {
                anchors { right: parent.right; rightMargin: 14 }
                height: parent.height
                spacing: 4
                Column {
                    visible: studio.busy && studio.kind === "film"
                    anchors.verticalCenter: parent.verticalCenter
                    Text { anchors.right: parent.right; text: studio.timer; color: lowLook.text; font { family: lowLook.font; pixelSize: 13; weight: Font.Medium; features: ({ tnum: 1 }) } }
                    Text { anchors.right: parent.right; text: studio.app.size(studio.recorder.bytes); color: lowLook.quiet; font { family: lowLook.font; pixelSize: 10; features: ({ tnum: 1 }) } }
                }
                Meter { visible: studio.kind === "film" && !studio.busy; anchors.verticalCenter: parent.verticalCenter; width: Math.min(120, pane.width / 2 - 60); numbers: false; look: lowLook; recorder: studio.recorder }
                Text { visible: studio.busy && studio.kind === "sound"; anchors.verticalCenter: parent.verticalCenter; text: studio.app.size(studio.recorder.bytes); color: lowLook.quiet; font { family: lowLook.font; pixelSize: 12; features: ({ tnum: 1 }) } }
                Key { visible: studio.recorder.state === "recording" || studio.recorder.state === "paused"; glyph: studio.recorder.state === "paused" ? "play" : "pause"; hint: studio.recorder.state === "paused" ? "Go On" : "Pause"; onClicked: studio.recorder.pause(studio.recorder.state === "recording") }
            }
        }
        Shield { anchors.fill: parent; enabled: menu.open; onTouched: menu.end() }
        MenuSheet {
            id: menu
            property point at
            property var chosenBy: null
            function end() { open = false; studio.forceActiveFocus() }
            look: studio.frame.sheetLook
            most: over.height - 16
            width: implicitWidth
            height: implicitHeight
            upwards: at.y - height > 8
            x: Math.max(8, Math.min(over.width - width - 8, at.x))
            y: upwards ? at.y - height - 8 : Math.min(over.height - height - 8, at.y + 34)
            onClosed: end()
            onChosen: i => { end(); if (chosenBy) chosenBy(i.id) }
        }
    }
    Component.onCompleted: { const kept = JSON.parse(store.remembered("shot", "{}")); for (const name of Object.keys(kept)) recorder.set(name, kept[name]) }
}
