pragma ComponentBehavior: Bound
import QtQuick
import "../vault" as V

// Export: what shall come out, how large it will be, and how long it takes.
V.Sheet {
    id: sheet
    required property var theatre
    readonly property var player: theatre.player
    readonly property bool film: player.film
    property string kind: "film"          // film, sound, moving, pictures
    property var given: ({ to: "mp4", codec: "h264", high: 0, quality: 70, megabytes: 0, sound: true, words: "", hardware: true, song: "m4a", moving: "gif", movingHigh: 360, movingRate: 12, pictures: "frame", picture: "png", every: 10, part: false })
    property string trouble: ""
    readonly property int tall: Math.min(player.natural.width, player.natural.height)
    readonly property bool marked: player.a >= 0 && player.b > player.a
    readonly property bool canHardware: photon.queue.hardware.indexOf(given.codec) >= 0

    readonly property var wish: {
        const g = given, part = g.part && marked ? { from: player.a, until: player.b } : {}
        const w = kind === "film" ? { kind: "film", to: g.to, codec: g.codec, high: g.high, quality: g.quality, megabytes: g.megabytes, sound: g.sound, words: g.words, hardware: g.hardware && canHardware }
            : kind === "sound" ? { kind: "sound", to: g.song, quality: g.quality }
            : kind === "moving" ? { kind: "moving", to: g.moving, high: g.movingHigh, rate: g.movingRate, quality: g.quality }
            : g.pictures === "frame" ? { kind: "frame", to: g.picture, from: player.at } : g.pictures === "sheet" ? { kind: "sheet", to: g.picture } : { kind: "frames", to: g.picture, every: g.every }
        if (g.words && kind === "film") w.wordsFrom = theatre.wordsFrom()
        return Object.assign(w, kind === "pictures" && g.pictures === "frame" ? {} : part)
    }
    readonly property var plan: { player.cutter.film; player.cutter.saving; photon.queue.checked; return open ? photon.plan(player, wish) : ({}) }

    function set(name, value) { const g = Object.assign({}, given); g[name] = value; if (name === "to" && value === "webm") g.codec = "vp9"; if (name === "to" && value !== "webm" && g.codec === "vp9") g.codec = "h264"; given = g; trouble = "" }
    function ask(list, name) { return (x, y) => theatre.popup(list.map(i => ({ id: String(i[0]), label: i[1], checked: given[name] === i[0] })), x, y, id => set(name, list.find(i => String(i[0]) === id)[0])) }
    function named(list, value) { const i = list.find(i => i[0] === value); return i ? i[1] : "" }
    readonly property var sizes: [[0, "As It Is" + (tall ? " (" + tall + "p)" : "")], [2160, "4K"], [1080, "1080p"], [720, "720p"], [480, "480p"]].filter(s => s[0] === 0 || s[0] < tall)
    readonly property var codecs: given.to === "webm" ? [["vp9", "VP9"], ["av1", "AV1"]] : [["h264", "H.264, plays everywhere"], ["hevc", "HEVC, half as large"]].concat(given.to === "mkv" ? [["vp9", "VP9"], ["av1", "AV1"]] : [])

    wide: 480
    title: "Export"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Export…", accent: true, off: plan.ready !== true }]
    onOpenChanged: if (open) { kind = film ? "film" : "sound"; trouble = "" }
    onCancelled: open = false
    onPressed: id => { if (!id) { open = false; return } theatre.exportAs(wish, kind === "pictures" && given.pictures === "frames" ? "" : wish.to, error => { if (error) trouble = error; else open = false }) }
    // About: it is made of what films like most need.
    extra: Text { width: 230; elide: Text.ElideRight; text: sheet.plan.ready ? "About " + photon.size(sheet.plan.bytes) + ", ready in " + (sheet.plan.seconds >= 60 ? "about " + Math.round(sheet.plan.seconds / 60) + " min" : sheet.plan.seconds >= 2 ? "about " + Math.round(sheet.plan.seconds) + " s" : "a moment") : ""; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }

    Room {
        sheet: sheet
        V.Segments { width: parent.width; look: sheet.look; items: [{ id: "film", label: "Film", off: !sheet.film }, { id: "sound", label: "Sound" }, { id: "moving", label: "Moving Picture", off: !sheet.film }, { id: "pictures", label: "Pictures", off: !sheet.film }]; chosen: sheet.kind; onPicked: id => { sheet.kind = id; sheet.trouble = "" } }
        Item { width: 1; height: 2 }

        Column {
            visible: sheet.kind === "film"
            width: parent.width
            spacing: 8
            Choice { readonly property var all: [["mp4", "MP4"], ["mkv", "Matroska"], ["mov", "QuickTime"], ["webm", "WebM"]]; width: parent.width; look: sheet.look; label: "Format"; shown: sheet.named(all, sheet.given.to); onOpened: (x, y) => sheet.ask(all, "to")(x, y) }
            Choice { width: parent.width; look: sheet.look; label: "Codec"; shown: sheet.named(sheet.codecs, sheet.given.codec); onOpened: (x, y) => sheet.ask(sheet.codecs, "codec")(x, y) }
            Choice { width: parent.width; look: sheet.look; label: "Size"; shown: sheet.named(sheet.sizes, sheet.given.high) || sheet.sizes[0][1]; onOpened: (x, y) => sheet.ask(sheet.sizes, "high")(x, y) }
            Item {
                width: parent.width
                height: 28
                V.Segments { id: by; x: 78; width: 190; look: sheet.look; items: [{ id: "quality", label: "Quality" }, { id: "size", label: "File Size" }]; chosen: sheet.given.megabytes > 0 ? "size" : "quality"; onPicked: id => sheet.set("megabytes", id === "size" ? Math.max(5, Math.round((sheet.plan.bytes || 5e7) / 1e6)) : 0) }
                V.Slide { visible: by.chosen === "quality"; anchors { left: by.right; leftMargin: 14; right: parent.right; verticalCenter: parent.verticalCenter } look: sheet.look; name: "Quality"; from: 30; to: 95; value: sheet.given.quality; onMoved: v => sheet.set("quality", Math.round(v)) }
                V.Field { id: most; visible: by.chosen === "size"; anchors { left: by.right; leftMargin: 14; verticalCenter: parent.verticalCenter } width: 74; look: sheet.look; text: String(sheet.given.megabytes); input.validator: IntValidator { bottom: 1; top: 99999 } input.onTextEdited: if (input.acceptableInput) sheet.set("megabytes", Number(input.text)); onSubmitted: sheet.submit() }
                Text { visible: most.visible; anchors { left: most.right; leftMargin: 8; verticalCenter: parent.verticalCenter } text: "MB at most"; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 12 } }
            }
            Choice { readonly property var all: [["", "None"], ["soft", "Can Be Turned Off"], ["burnt", "Part of the Picture"]]; visible: sheet.player.words.length > 0; width: parent.width; look: sheet.look; label: "Subtitles"; shown: sheet.named(all, sheet.given.words); onOpened: (x, y) => sheet.ask(all, "words")(x, y) }
            V.Check { x: 78; width: parent.width - 78; look: sheet.look; text: "With sound"; on: sheet.given.sound; onToggled: on => sheet.set("sound", on) }
            V.Check { x: 78; visible: sheet.canHardware; width: parent.width - 78; look: sheet.look; text: "Faster, with the graphics processor"; on: sheet.given.hardware; onToggled: on => sheet.set("hardware", on) }
        }
        Column {
            visible: sheet.kind === "sound"
            width: parent.width
            spacing: 8
            Choice { readonly property var all: [["m4a", "AAC (M4A)"], ["mp3", "MP3"], ["opus", "Opus"], ["flac", "FLAC, nothing is lost"], ["wav", "WAV, nothing is lost"]]; width: parent.width; look: sheet.look; label: "Format"; shown: sheet.named(all, sheet.given.song); onOpened: (x, y) => sheet.ask(all, "song")(x, y) }
            Dial { visible: sheet.given.song !== "flac" && sheet.given.song !== "wav"; width: parent.width; look: sheet.look; label: "Quality"; from: 30; to: 95; first: 70; value: sheet.given.quality; shown: Math.round(value) + " %"; onMoved: v => sheet.set("quality", Math.round(v)) }
        }
        Column {
            visible: sheet.kind === "moving"
            width: parent.width
            spacing: 8
            V.Segments { x: 78; width: parent.width - 78; look: sheet.look; items: [{ id: "gif", label: "GIF" }, { id: "webp", label: "WebP" }, { id: "avif", label: "AVIF" }]; chosen: sheet.given.moving; onPicked: id => sheet.set("moving", id) }
            Choice { readonly property var all: [[240, "240p"], [360, "360p"], [480, "480p"], [720, "720p"]]; width: parent.width; look: sheet.look; label: "Size"; shown: sheet.named(all, sheet.given.movingHigh); onOpened: (x, y) => sheet.ask(all, "movingHigh")(x, y) }
            Dial { width: parent.width; look: sheet.look; label: "Pictures"; from: 5; to: 30; first: 12; step: 1; value: sheet.given.movingRate; shown: Math.round(value) + " / s"; onMoved: v => sheet.set("movingRate", Math.round(v)) }
        }
        Column {
            visible: sheet.kind === "pictures"
            width: parent.width
            spacing: 8
            V.Segments { x: 78; width: parent.width - 78; look: sheet.look; items: [{ id: "frame", label: "This One" }, { id: "frames", label: "Many" }, { id: "sheet", label: "Contact Sheet" }]; chosen: sheet.given.pictures; onPicked: id => sheet.set("pictures", id) }
            Choice { readonly property var all: [["png", "PNG, nothing is lost"], ["jpg", "JPEG"]]; width: parent.width; look: sheet.look; label: "Format"; shown: sheet.named(all, sheet.given.picture); onOpened: (x, y) => sheet.ask(all, "picture")(x, y) }
            Dial { visible: sheet.given.pictures === "frames"; width: parent.width; look: sheet.look; label: "One every"; from: 1; to: 60; first: 10; step: 1; value: sheet.given.every; shown: Math.round(value) + " s"; onMoved: v => sheet.set("every", Math.round(v)) }
        }
        V.Check { x: 78; visible: sheet.marked && !(sheet.kind === "pictures" && sheet.given.pictures === "frame"); width: parent.width - 78; look: sheet.look; text: "Only from " + photon.clock(sheet.player.a) + " to " + photon.clock(sheet.player.b); on: sheet.given.part; onToggled: on => sheet.set("part", on) }
        Text { readonly property string words: sheet.trouble || sheet.plan.trouble || sheet.plan.how || ""; visible: words !== ""; width: parent.width; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: words; color: sheet.trouble || sheet.plan.trouble ? sheet.look.red : sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
