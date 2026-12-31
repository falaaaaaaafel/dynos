pragma ComponentBehavior: Bound
import QtQuick
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Deeds.js" as Deeds
import "Menus.js" as Menus
import "Shape.js" as Shape

// All that happens in a window that plays: the picture and what lies on it, the controls that come and go, the bench for
// cutting, the panels and the questions. `win` is the window (FilmWindow.qml), `app` what all windows share.
FocusScope {
    id: theatre
    required property var look
    required property var frame
    required property var player
    required property var app
    property var win: null
    property var store: desk
    property bool full: false
    property bool floats: false
    property bool fronts: true            // the window has the keyboard

    readonly property bool film: player.film
    // Dark as soon as it is known that a film comes, not only when it is there.
    readonly property bool dim: film || player.loading && player.index >= 0 && player.index < player.list.length && !player.list[player.index].sound
    readonly property var cutter: player.cutter
    readonly property alias loudness: loudness
    property bool playlist: false
    property string panel: ""             // info, picture, sound, words
    property bool editing: false
    property var mark: ({ kind: "", index: -1 }) // what is chosen on the bench: clip, title, patch
    property int trimming: 0
    readonly property bool cropping: cutter.cropping
    readonly property real mostZoom: Math.max(2, Math.min(400, player.length / 2))
    readonly property bool empty: !player.open && !player.loading && player.trouble === "" && player.list.length === 0
    signal probed(var picture)
    signal preferred(var prefs)

    // ---- settings: the same for all windows
    readonly property var usual: ({ starts: true, resumes: true, folder: false, shapes: true, curve: true, loud: false, closes: false, scope: "histogram" })
    property var prefs: Object.assign({}, usual, JSON.parse(store.remembered("prefs", "{}")))
    function prefer(some) { prefs = Object.assign({}, prefs, some); store.remember("prefs", JSON.stringify(prefs)); preferred(prefs) }
    onPrefsChanged: { player.resumes = prefs.resumes; if (!prefs.loud && player.volume > 1) player.volume = 1 }

    // ---- what the menus say
    readonly property var state: ({
        open: player.open, film: film, remote: player.remote, can: cutter.can, playing: player.playing, speed: player.speed, loop: player.loop, shuffle: player.shuffle, count: player.list.length, hasNext: player.hasNext,
        chapters: player.chapters, chapter: player.chapter, marked: player.a >= 0 || player.b >= 0, range: player.a >= 0 && player.b > player.a, voices: player.voices, words: player.words, word2: player.word2,
        wordsOn: player.lettering.shown && player.words.some(w => w.on), presets: player.presets(), preset: player.sound.preset, mix: player.sound.mix, night: player.sound.night, even: player.sound.even, muted: player.muted,
        fill: player.picture.fill, bars: player.picture.bars.length > 0, aspect: player.picture.aspect, full: full, floats: floats, playlist: playlist, panel: panel, curve: prefs.curve,
        editing: editing, edited: cutter.active, unsaved: cutter.unsaved, undo: cutter.undoName, redo: cutter.redoName, silent: cutter.film.silent === true, sound: cutter.film.sound || "",
        chosen: mark.kind === "clip" ? cutter.chosen >= 0 && (cutter.film.pieces || []).length > 1 : mark.kind !== "", recent: app.recent, exports: app.queue.count, clock: t => app.clock(t)
    })
    readonly property var menus: Menus.all(state)
    function run(id) { stir(); Deeds.run(theatre, id) }
    Keys.onPressed: e => pressed(e)
    function pressed(e) {
        if (over.asks) return
        if (e.key === Qt.Key_Escape) { e.accepted = true; back(); return }
        if (cropping && (e.key === Qt.Key_Return || e.key === Qt.Key_Enter)) { e.accepted = true; endCrop(true); return }
        const i = Menus.find(menus, Menus.pressed(e))
        if (i) { e.accepted = true; if (!i.off) run(i.id) }
    }
    function back() {                     // Escape: out of the innermost thing one is in
        if (cropping) endCrop(false)
        else if (over.jobs) over.jobs = false
        else if (editing) edit(false)
        else if (panel) panel = ""
        else if (full) win.setFull(false)
    }

    // ---- files
    function folder() { return player.path && !player.remote ? player.path.slice(0, player.path.lastIndexOf("/")) || "/" : "" }
    function openMore(paths) { if (player.open || player.loading) win.newWindow(paths); else openHere(paths) }
    function openHere(paths) {
        if (!paths.length) return
        leave(() => {
            const all = prefs.folder && paths.length === 1 ? app.beside(paths[0]) : paths
            player.load(all, prefs.starts, Math.max(0, all.indexOf(paths[0])))
        })
    }
    function dropped(paths) {
        if (editing) { cutter.append(paths); return }
        openHere(paths)                   // subtitles find their film: Player.load
    }
    function pick(i) { leave(() => player.pick(i)) }
    function drop(i) { if (i === player.index) leave(() => player.drop(i)); else player.drop(i) }
    function keepOnlyThis() { for (let i = player.list.length - 1; i >= 0; --i) if (i !== player.index) player.drop(i) }
    // Before this film goes away: if it was edited and not saved, one is asked.
    function leave(then) {
        if (!cutter.unsaved) { then(); return }
        ask.put({ title: "Save the changes to “" + player.title + "”?", text: "The original file is as it was. What you have cut is lost if you do not save it.", buttons: [{ id: "", label: "Cancel" }, { id: "no", label: "Don’t Save", danger: true }, { id: "yes", label: "Save…", accent: true }] },
            id => { if (id === "no") { cutter.revert(); then() } else if (id === "yes") save(false) })
    }
    function save(elsewhere) { if (!cutter.can) return; saving.elsewhere = elsewhere || !cutter.active; saving.open = true }
    function saveTo(elsewhere, exact) {
        const first = cutter.film.pieces[0].source, ending = first.slice(first.lastIndexOf(".") + 1)
        const go = to => { const wrong = app.save(player, exact, to); if (wrong) ask.put({ title: "This cannot be saved", text: wrong, buttons: [{ id: "", label: "OK", accent: true }] }, null); else say("Saving…") }
        if (elsewhere) app.chooser.save("Save As", app.proposal(player, /^(mp4|mov|m4v|mkv|webm|m4a|mp3|flac|ogg|opus|wav)$/i.test(ending) ? ending.toLowerCase() : "mkv", "Edited"), paths => go(paths[0])); else go(first)
    }
    function showExport() { app.queue.check(); exporting.open = true }
    function exportAs(wish, ending, tell) {
        const note = wish.kind === "film" && wish.high ? wish.high + "p" : wish.kind === "sheet" ? "Sheet" : wish.kind === "frames" ? "Pictures" : ""
        app.chooser.save("Export", app.proposal(player, ending, note), paths => { const wrong = app.exportTo(player, wish, paths[0]); tell(wrong); if (!wrong) say("Exporting…") })
    }
    function wordsFrom() {                // the subtitles that are seen, as the export wants them: a file, or their number
        const w = player.words.find(w => w.on) || player.words[0]
        return !w ? "" : w.external ? w.file : String(player.words.filter(o => !o.external).findIndex(o => o.id === w.id))
    }
    function askAddress() {
        ask.put({ title: "Open Address", text: "A direct link to a film, a sound or a stream, also in your own network.", fields: [{ id: "to", value: /^\w+:\/\/\S+$/.test(store.pasted()) ? store.pasted().trim() : "" }], buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Open", accent: true }] },
            (id, got) => { if (!id) return; const wrong = app.wrongAddress(got.to); if (wrong) say(wrong); else openMore([got.to.trim()]) })
    }
    function askTime() {
        ask.put({ title: "Go to Time", text: "For example 1:23, 90, 50 % or +30.", fields: [{ id: "to", value: app.clock(player.at) }], buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Go", accent: true }] },
            (id, got) => { if (!id) return; const t = player.timeOf(got.to); if (t >= 0) player.go(t); else say("“" + got.to + "” is no time.") })
    }
    function discard(rest) {
        ask.put({ title: "Delete this recording?", text: "It was cut short, but what is there can still be saved. Once deleted, it cannot be brought back.", buttons: [{ id: "", label: "Keep" }, { id: "no", label: "Delete", danger: true }] }, id => { if (id) app.recorder.discard(rest.folder) })
    }

    // ---- cutting
    function edit(on) { if (on && !cutter.can) return; editing = on; if (on) { panel = ""; if (mark.kind === "") choose("clip", pieceAt(player.at)) } else { choose("", -1); if (cropping) endCrop(true) } }
    function pieceAt(t) { const all = cutter.film.pieces || []; let i = 0; all.forEach((p, n) => { if (p.start <= t + 0.001) i = n }); return all.length ? i : -1 }
    function choose(kind, index) { mark = { kind: index < 0 ? "" : kind, index: index }; cutter.chosen = kind === "clip" ? index : -1 }
    function remove() {
        if (mark.kind === "clip") { const i = cutter.chosen; if (cutter.remove(i)) choose("clip", Math.min(i, cutter.film.pieces.length - 1)); else say("The last clip stays.") }
        else if (mark.kind === "title") { cutter.removeTitle(mark.index); choose("", -1) }
        else if (mark.kind === "patch") { cutter.removePatch(mark.index); choose("", -1) }
    }
    function lengthOf(source) { return cutter.lengthOf(source) }
    function addTitle() { edit(true); const i = cutter.addTitle("Title", player.at, Math.min(player.length, player.at + 4)); choose("title", i); Qt.callLater(bench.write) }
    function addPatch() { edit(true); choose("patch", cutter.addPatch(player.at, Math.min(player.length, player.at + 4))) }
    property rect cut: Qt.rect(0, 0, 1, 1)
    property real shape: 0                // of the crop, in pixels: width / height
    function crop() { if (cropping) { endCrop(true); return } edit(true); player.play(false); const c = cutter.film.crop; cut = Qt.rect(c[0], c[1], c[2], c[3]); shape = 0; cutter.cropping = true }
    function endCrop(keep) { cutter.cropping = false; if (keep) cutter.crop(cut.x, cut.y, cut.width, cut.height) }
    function shapeCrop(ratio) {           // the largest one of this shape around the same middle
        shape = ratio
        if (!(ratio > 0)) return
        const r = ratio * player.natural.height / player.natural.width, w = Math.min(1, r), h = w / r, x = cut.x + cut.width / 2, y = cut.y + cut.height / 2
        cut = Qt.rect(Math.max(0, Math.min(1 - w, x - w / 2)), Math.max(0, Math.min(1 - h, y - h / 2)), w, h)
    }
    function zoomStrip(by) { bench.strip.zoom = Math.max(1, Math.min(mostZoom, bench.strip.zoom * by)) }
    function onClip() { return Menus.join([{ id: "split", label: "Split Here", key: "⌘Y" }, { id: "delete", label: "Delete", key: "⌫", off: !state.chosen || undefined }], [{ id: "append", label: "Add Clip to End…" }]) }
    function ofSound() { return Menus.join([{ id: "silence", label: "Remove Sound", checked: state.silent }, { id: "replace-sound", label: state.sound ? "Use Its Own Sound" : "Replace Sound…" }], [{ id: "mute-range", label: "Mute from Start to End Mark", off: !state.range || undefined }]) }

    // ---- the window
    function reshape(how) {
        if (!film || full || !win || !win.room) return
        const n = player.natural, room = win.room(), dots = win.dots(), side = playlist && frame.sideShown ? frame.sideWidth : 0
        const free = Qt.size(room.width - side, room.height)
        const s = how === "open" ? Shape.open(n, free, dots) : how === "fit" ? Shape.fit(n, free) : how === "bigger" ? Shape.grown(n, Qt.size(width, height), free, 1.25) : how === "smaller" ? Shape.grown(n, Qt.size(width, height), free, 0.8)
            : how === "keep" ? Shape.grown(n, Qt.size(width, height), free, 1) : Shape.actual(n, free, dots, how === "half" ? 0.5 : how === "double" ? 2 : 1)
        win.resize(s.width + side, s.height)
    }
    property bool shaped: false           // the window has the shape of this film
    // What there is to come back to after a restart: the list, and where it was. The film stands still then, in the window as it was.
    readonly property var held: ({ list: app.isPrivate ? [] : player.list.map(f => f.path), index: player.index })
    property bool asLeft: false
    function resume(state) { if (!state.list || !state.list.length) return; asLeft = true; player.load(state.list, false, Math.max(0, state.index)) }
    function takeShape() {
        if (asLeft && film) { asLeft = false; shaped = true; return }
        if (!prefs.shapes || !film || full || editing || !(player.natural.width > 0)) return
        reshape(shaped ? "keep" : "open")
        shaped = true
    }
    Timer { id: shaper; interval: 0; onTriggered: theatre.takeShape() }
    function setFloats(on) { floats = on; win.pin(on); if (on && film && !full) { const s = Shape.grown(player.natural, Qt.size(400, 225), Qt.size(1e5, 1e5), 1); win.resize(s.width, s.height) } say(on ? "Stays on top" : "No longer on top") }
    Connections {
        target: theatre.player
        function onOpened() { theatre.shaped = theatre.shaped && theatre.player.index > 0; shaper.restart(); measure.restart(); if (theatre.player.resumed > 0) theatre.say("Goes on at " + theatre.app.clock(theatre.player.resumed)); if (theatre.panel === "picture" && !theatre.film || theatre.panel === "words" && !theatre.film) theatre.panel = "info" }
        function onNaturalChanged() { if (theatre.shaped) shaper.restart() }
        function onFileChanged() { if (theatre.editing && !theatre.cutter.can) theatre.edit(false) }
        function onSaid(text) { theatre.say(text) }
        function onPlayingChanged() { theatre.stir(); if (theatre.player.ended && !theatre.player.hasNext && theatre.prefs.closes && theatre.player.loop === "" && !theatre.cutter.unsaved && !theatre.editing) theatre.win.close() }
        function onSoundChanged() { keep.restart() }
        function onPictureChanged() { keep.restart() }
        function onLetteringChanged() { keep.restart() }
        function onVolumeChanged() { keep.restart() }
    }
    Connections { target: theatre.cutter; function onSaid(text) { theatre.say(text) } }
    Connections { target: theatre.app; function onSaid(text) { theatre.say(text) } }
    Timer { id: keep; interval: 800; onTriggered: if (!theatre.app.isPrivate) theatre.store.remember("sound", JSON.stringify({ sound: theatre.player.sound, picture: theatre.player.picture, lettering: theatre.player.lettering, volume: theatre.player.volume })) }

    // ---- sound
    Loudness {
        id: loudness
        property bool may: false          // not at once: first the film has to start
        readonly property bool wanted: theatre.player.open && !theatre.player.remote && theatre.player.voices.length > 0 && theatre.player.length > 0 && (theatre.prefs.curve || !theatre.film || theatre.editing || theatre.panel === "sound" || theatre.panel === "info" || theatre.player.sound.even)
        path: may && wanted ? theatre.player.path : ""
        keep: !theatre.app.isPrivate
        onMeasured: theatre.even()
        onPathChanged: theatre.even()
    }
    Timer { id: measure; interval: theatre.film ? 1500 : 60; onTriggered: loudness.may = true }
    Connections { target: theatre.player; function onSoundChanged() { theatre.even() } }
    function even() { player.setSound("level", player.sound.even && loudness.ready ? Math.max(-12, Math.min(12, -16 - loudness.integrated)) : 0) } // −16 LUFS, never by more than 12 dB
    function louder(way) {
        const most = prefs.loud ? 2 : 1, v = Math.max(0, Math.min(most, Math.round((player.volume + 0.05 * way) * 20) / 20))
        player.volume = v
        say("Volume " + Math.round(v * 100) + " %")
    }
    function backwards() { return player.backwards }

    // ---- what is seen
    property bool resting: false          // the pointer has not moved for a while
    readonly property bool shown: !film || !player.playing || !resting || editing || panel !== "" || over.busy || controls.hovered || controls.scrubbing || reach.atBar
    property real light: shown ? 1 : 0    // of all that lies on the film
    Behavior on light { NumberAnimation { duration: theatre.shown ? 130 : 420; easing.type: Easing.InOutQuad } }
    function stir() { resting = false; still.restart() }
    Timer { id: still; interval: 2400; onTriggered: theatre.resting = true }
    onFilmChanged: stir()
    function say(text) { hud.say(text) }
    function show(what) { (what === "keys" ? keys : settings).open = true }
    function popup(items, x, y, then, upwards) {
        const p = over.mapFromItem(null, x, y)
        if (!items.length) return
        menu.chosenBy = then
        menu.items = items
        menu.upwards = upwards === true
        menu.at = Qt.point(p.x, p.y)
        menu.open = true
    }
    function showJobs() { over.jobs = !over.jobs }

    Rectangle { anchors.fill: parent; color: "#000000"; visible: theatre.dim }

    readonly property rect room: editing || cropping ? Qt.rect(14, Corner.BAR + 4, width - 28, height - Corner.BAR - 4 - (cropping ? 72 : bench.height + 26)) : Qt.rect(0, 0, width, height)
    readonly property rect spot: {       // where the picture itself is, without the black around it
        const r = Shape.place(player.natural, room.width, room.height, player.picture.fill && !editing && !cropping)
        return Qt.rect(room.x + r.x, room.y + r.y, r.width, r.height)
    }
    Picture {
        id: picture
        readonly property bool cover: !theatre.film && theatre.player.cover
        x: cover ? listening.cover.x : theatre.room.x
        y: cover ? listening.y + listening.cover.y : theatre.room.y
        z: cover ? 2 : 0
        width: cover ? listening.cover.width : theatre.room.width
        height: cover ? listening.cover.height : theatre.room.height
        opacity: theatre.film || cover ? 1 : 0
        player: theatre.player
        probing: theatre.film && theatre.panel === "picture"
        onProbed: p => theatre.probed(p)
    }
    Item {                                // what lies on it
        id: stage
        visible: theatre.film
        x: theatre.spot.x
        y: theatre.spot.y
        width: theatre.spot.width
        height: theatre.spot.height
        Repeater {                        // nobody shall see what is here: eight squares across, from the picture itself
            model: theatre.cutter.film.patches || []
            Item {
                id: patch
                required property var modelData
                required property int index
                readonly property rect box: Qt.rect(modelData.where[0], modelData.where[1], modelData.where[2], modelData.where[3])
                visible: theatre.player.at >= modelData.from && theatre.player.at <= modelData.to && !theatre.cropping
                x: box.x * stage.width
                y: box.y * stage.height
                width: box.width * stage.width
                height: box.height * stage.height
                Rectangle { anchors.fill: parent; color: "#2a2a2c" }
                ShaderEffectSource { anchors.fill: parent; sourceItem: picture; sourceRect: Qt.rect(stage.x - picture.x + patch.x, stage.y - picture.y + patch.y, patch.width, patch.height); textureSize: Qt.size(8, Math.max(2, Math.round(8 * patch.height / Math.max(1, patch.width)))); smooth: true }
            }
        }
        Repeater {
            model: theatre.cutter.film.titles || []
            TitleView {
                id: words
                required property var modelData
                required property int index
                visible: !theatre.cropping && theatre.player.at >= modelData.from - 0.001 && theatre.player.at <= modelData.to
                anchors.fill: parent
                title: modelData
                Item {                    // taken by its words
                    visible: theatre.editing
                    readonly property real high: stage.height * words.modelData.size * 1.5 * words.modelData.text.split("\n").length
                    x: words.modelData.x * stage.width - width / 2
                    y: words.modelData.y * stage.height - high / 2
                    width: Math.min(stage.width, stage.height * words.modelData.size * 0.62 * Math.max.apply(null, words.modelData.text.split("\n").map(l => l.length)) + 24)
                    height: high
                    Rectangle { anchors.fill: parent; radius: 6; color: "transparent"; visible: theatre.mark.kind === "title" && theatre.mark.index === words.index; border { width: 1.5; color: "#ffffff" } }
                    HoverHandler { cursorShape: Qt.SizeAllCursor }
                    TapHandler { onTapped: theatre.choose("title", words.index); onDoubleTapped: bench.write() }
                    DragHandler {
                        target: null
                        property point from
                        onActiveChanged: { if (active) { from = Qt.point(words.modelData.x, words.modelData.y); theatre.choose("title", words.index); theatre.cutter.hold(true) } else theatre.cutter.hold(false) }
                        onActiveTranslationChanged: if (active) theatre.cutter.setTitle(words.index, { x: from.x + activeTranslation.x / stage.width, y: from.y + activeTranslation.y / stage.height })
                    }
                }
            }
        }
        Rectangle { anchors.fill: parent; color: "#000000"; opacity: theatre.cutter.active ? 1 - theatre.cutter.fadeAt(theatre.player.at) : 0; visible: opacity > 0 }
        Loader {
            anchors.fill: parent
            active: theatre.editing && theatre.mark.kind === "patch" && !theatre.cropping
            sourceComponent: Frame {
                readonly property var patch: (theatre.cutter.film.patches || [])[theatre.mark.index] || null
                look: theatre.look
                visible: patch !== null
                box: patch ? Qt.rect(patch.where[0], patch.where[1], patch.where[2], patch.where[3]) : Qt.rect(0, 0, 1, 1)
                onBegun: theatre.cutter.hold(true)
                onPulled: b => theatre.cutter.setPatch(theatre.mark.index, { where: [b.x, b.y, b.width, b.height] })
                onEnded: theatre.cutter.hold(false)
            }
        }
        Loader {
            anchors.fill: parent
            active: theatre.cropping
            sourceComponent: Frame { look: theatre.look; box: theatre.cut; thirds: true; dims: true; ratio: theatre.shape > 0 ? theatre.shape * theatre.player.natural.height / theatre.player.natural.width : 0; onPulled: b => theatre.cut = b }
        }
    }

    // ---- without a film
    Welcome { anchors.fill: parent; visible: theatre.empty; look: theatre.look; theatre: theatre }
    SoundView { id: listening; visible: theatre.player.open && !theatre.film; x: 0; y: Corner.BAR; width: parent.width; height: parent.height - Corner.BAR - (theatre.editing ? bench.height : controls.height) - 30; look: theatre.look; theatre: theatre }
    Column {
        visible: theatre.player.trouble !== "" && !theatre.player.open && !theatre.player.loading
        anchors.centerIn: parent
        width: Math.min(420, parent.width - 48)
        spacing: 12
        Glyph { anchors.horizontalCenter: parent.horizontalCenter; name: "circle-alert"; size: 30; line: 1.5; color: theatre.look.quiet }
        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: theatre.player.trouble; color: theatre.look.text; font { family: theatre.look.font; pixelSize: 14 } }
        GlassButton { anchors.horizontalCenter: parent.horizontalCenter; look: theatre.look; flat: true; text: "Open Another…"; onClicked: theatre.run("open") }
    }

    // ---- the hand on the film
    HoverHandler { id: pointer; cursorShape: theatre.shown ? Qt.ArrowCursor : Qt.BlankCursor }
    // Over the whole window, side panel and bar too: the three lights must come wherever the pointer goes.
    HoverHandler {
        id: reach
        parent: theatre.frame
        property point was
        readonly property bool atBar: hovered && point.position.y < theatre.frame.barHeight
        onPointChanged: { const p = point.position; if (Math.abs(p.x - was.x) + Math.abs(p.y - was.y) > 1.5) { was = Qt.point(p.x, p.y); theatre.stir() } }
        onHoveredChanged: if (hovered) theatre.stir(); else theatre.resting = true
    }
    TapHandler {
        enabled: theatre.film && !theatre.editing && !theatre.cropping
        exclusiveSignals: TapHandler.SingleTap | TapHandler.DoubleTap
        onSingleTapped: { theatre.forceActiveFocus(); theatre.run("toggle") }
        onDoubleTapped: theatre.run("full")
    }
    TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => { const at = theatre.mapToItem(null, p.position.x, p.position.y); theatre.popup(Menus.short(theatre.state), at.x, at.y, theatre.run) } }
    DragHandler { target: null; enabled: theatre.film && !theatre.editing && !theatre.cropping; onActiveChanged: if (active) theatre.frame.moved() }
    WheelHandler {                        // up and down how loud, sideways through time
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Vertical
        enabled: theatre.film && !theatre.editing
        property real sum: 0
        onWheel: e => { sum += e.angleDelta.y; while (Math.abs(sum) >= 60) { theatre.louder(Math.sign(sum)); sum -= 60 * Math.sign(sum) } }
    }
    WheelHandler {
        acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
        orientation: Qt.Horizontal
        enabled: theatre.film && !theatre.editing
        onWheel: e => theatre.player.go(theatre.player.at - e.angleDelta.x / 120 * 2, false)
    }
    DropArea {
        anchors.fill: parent
        keys: ["text/uri-list"]
        onDropped: d => { d.accept(Qt.CopyAction); theatre.dropped(d.urls.map(u => theatre.app.local(String(u)))) }
        Rectangle { anchors { fill: parent; margins: 6 } visible: parent.containsDrag; z: 9; radius: Corner.WINDOW - 6; color: "transparent"; border { width: 3; color: theatre.look.accent } }
    }

    // ---- glass above the window's own content
    // Blurring is what costs most of a picture's time, so each takes no more than lies behind its own glass and the light that
    // bends in from its rim. While editing, the film ends above the bar: behind that is only black, which never changes.
    readonly property real bend: 34
    Rectangle { id: black; visible: false; width: over.width; height: over.height; color: "#000000" }
    GlassGround {
        id: below
        readonly property Item pill: theatre.cropping ? cropper : theatre.editing ? bench : controls
        of: (theatre.editing || theatre.cropping) && theatre.film ? black : theatre.frame.sheetLook.ground.of
        live: theatre.light > 0 && pill.visible
        area: Qt.rect(Math.max(0, pill.x - theatre.bend), Math.max(0, pill.y - theatre.bend), Math.max(1, Math.min(over.width, pill.width + 2 * theatre.bend)), Math.max(1, Math.min(over.height, pill.height + 2 * theatre.bend)))
    }
    GlassGround { id: beside; of: below.of; live: aside.visible; area: Qt.rect(Math.max(0, aside.x - theatre.bend), Math.max(0, aside.y - theatre.bend), Math.max(1, over.width - Math.max(0, aside.x - theatre.bend)), Math.max(1, aside.height + 2 * theatre.bend)) }
    Look { id: lowLook; dark: theatre.look.dark; accent: theatre.look.accent; solid: theatre.look.solid; ground: below }
    Look { id: sideLook; dark: theatre.look.dark; accent: theatre.look.accent; solid: theatre.look.solid; ground: beside }
    BarFade { frame: theatre.frame; light: theatre.light; glass: theatre.app.queue.count > 0; film: theatre.film && !theatre.editing }

    Item {
        id: over
        parent: theatre.frame
        anchors.fill: parent
        z: 10
        property bool jobs: false
        readonly property real edge: width - theatre.width // the drawer
        readonly property bool asks: ask.open || saving.open || exporting.open || settings.open || keys.open
        readonly property bool glass: menu.there || ask.there || saving.there || exporting.there || settings.there || keys.there || jobs || hud.there
        readonly property bool busy: menu.open || asks || jobs
        readonly property var sheetLook: theatre.frame.sheetLook
        onAsksChanged: if (!asks) theatre.forceActiveFocus()
        Keys.onPressed: e => theatre.pressed(e) // the keyboard may be in something that lies here
        Binding { target: theatre.frame; property: "sheets"; value: over.glass }

        Controls {
            id: controls
            visible: theatre.player.list.length > 0 && !theatre.editing && !theatre.cropping && theatre.light > 0 && (theatre.player.open || theatre.player.loading)
            opacity: theatre.light
            width: Math.min(implicitWidth, theatre.width - 24)
            x: over.edge + Math.round((theatre.width - width) / 2)
            y: over.height - height - (theatre.width < 560 ? 12 : 18)
            look: lowLook
            theatre: theatre
        }
        EditBar { id: bench; visible: theatre.editing && !theatre.cropping; x: over.edge + 12; y: over.height - height - 12; width: theatre.width - 24; look: lowLook; theatre: theatre }
        CropBar { id: cropper; visible: theatre.cropping; x: over.edge + Math.round((theatre.width - width) / 2); y: over.height - height - 14; look: lowLook; theatre: theatre }
        SidePanel {
            id: aside
            readonly property bool clear: !controls.visible || controls.x + controls.width + 12 <= x
            visible: theatre.panel !== "" && !theatre.editing && theatre.player.open
            page: theatre.panel
            width: Math.min(300, theatre.width - 24)
            x: over.width - width - 12
            y: Corner.BAR
            height: (clear ? over.height - 12 : controls.y - 10) - y
            look: sideLook
            theatre: theatre
        }
        Hud { id: hud; look: over.sheetLook; x: over.edge + Math.round((theatre.width - width) / 2); y: Corner.BAR + 6 }
        MouseArea { anchors.fill: parent; enabled: over.jobs || menu.open; acceptedButtons: Qt.AllButtons; onPressed: { over.jobs = false; menu.end() } onWheel: w => w.accepted = true }
        JobPanel { visible: over.jobs; x: over.width - width - 12; y: Corner.BAR; look: over.sheetLook; theatre: theatre }
        V.Ask { id: ask; look: over.sheetLook }
        SaveSheet { id: saving; look: over.sheetLook; theatre: theatre }
        ExportSheet { id: exporting; look: over.sheetLook; theatre: theatre }
        SettingsSheet { id: settings; look: over.sheetLook; theatre: theatre }
        KeysSheet { id: keys; look: over.sheetLook; menus: theatre.menus }
        MenuSheet {
            id: menu
            property point at
            property var chosenBy: null
            function end() { open = false; if (!over.asks) theatre.forceActiveFocus() }
            look: over.sheetLook
            most: over.height - 16
            width: implicitWidth
            height: implicitHeight
            leftwards: at.x > over.width / 2
            x: Math.max(8, Math.min(over.width - width - 8, at.x))
            y: Math.max(8, Math.min(over.height - height - 8, upwards ? at.y - height : at.y))
            onClosed: end()
            onChosen: i => { end(); if (menu.chosenBy) menu.chosenBy(i.id) }
        }
    }
    Component.onCompleted: { const kept = store.remembered("sound", ""); if (kept) player.recall(JSON.parse(kept)); player.resumes = prefs.resumes; stir() }
}
