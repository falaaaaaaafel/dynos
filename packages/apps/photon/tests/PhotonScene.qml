import QtQuick
import "../shell/kit"
import "../shell/look"
import "../apps/photon"
import "../apps/photon/Menus.js" as Menus

// A window of Photon without the window. PLAY names what the user does in it.
Item {
    id: scene
    implicitWidth: 960
    implicitHeight: 540
    readonly property bool records: stage.play.startsWith("record")
    property var player: records ? null : photon.make()
    readonly property Look look: Look { dark: desk.dark || !scene.records && scene.theatre && scene.theatre.dim || stage.play.startsWith("record-film"); accent: desk.accent; solid: desk.solid }
    property var theatre: play.item
    property bool told: false
    function at(t) {
        if (t > 2 && !told) { told = true; if (!records && !player.open && stage.play !== "welcome" && stage.play !== "wrong") stage.say("WARNING it did not open: " + player.trouble + " " + player.loading) }
        while (steps.length && t >= steps[0][0]) steps.shift()[1]()
    }

    readonly property var steps: {
        const T = () => scene.theatre, R = id => () => scene.theatre.run(id), film = stage.home + "/Movies/The Quiet Coast.mp4"
        const opens = [0.05, () => { T().openHere([film]) }], waits = [0.6, () => { scene.player.go(42) }]
        const paused = [0.9, () => scene.player.play(false)]
        const lists = {
            welcome: [],
            film: [opens, waits],
            paused: [opens, waits, paused],
            info: [opens, waits, paused, [1, R("panel:info")]],
            picture: [opens, waits, [1, R("panel:picture")]],
            sound: [opens, waits, paused, [1, R("panel:sound")]],
            words: [opens, waits, paused, [1, R("panel:words")]],
            playlist: [[0.05, () => { T().openHere(["The Quiet Coast.mp4", "Harbour at Night.mkv", "Tide Table.mov", "Low Sun.webm", "Field Recording.flac"].map(n => stage.home + "/Movies/" + n)) }], waits, paused, [1, R("playlist")]],
            chapters: [opens, waits, paused, [1, R("playlist")], [1.1, () => { drawer.chapters = true }]],
            menu: [opens, waits, paused, [1, () => T().popup(Menus.short(T().state), 520, 120, () => {})]],
            speed: [opens, waits, paused, [1, () => { T().player.speed = 1.5 }]],
            edit: [opens, waits, paused, [1, R("edit")], [1.1, () => { const c = scene.player.cutter; scene.player.go(30); c.split(30); c.split(70); c.set(0, "fadeIn", 3); c.set(1, "speed", 2); T().choose("clip", 1) }], [1.3, () => { T().addTitle() }], [1.4, () => { const c = scene.player.cutter; c.setTitle(0, { text: "The Quiet Coast" }); c.addPatch(33, 41); T().choose("clip", 1) }]],
            crop: [opens, waits, paused, [1, R("crop")], [1.2, () => T().shapeCrop(2.39)]],
            export: [opens, waits, paused, [1, R("export")]],
            save: [opens, waits, paused, [1, () => { scene.player.cutter.split(30); scene.player.cutter.split(70); scene.player.cutter.remove(1) }], [1.2, R("save")]],
            keys: [opens, waits, paused, [1, R("keys")]],
            settings: [opens, waits, paused, [1, R("settings")]],
            time: [opens, waits, paused, [1, R("time")]],
            song: [[0.05, () => T().openHere([stage.home + "/Music/Field Recording.flac"])], [0.6, () => scene.player.go(61)]],
            swap: [opens, waits, [1.2, () => T().openHere([stage.home + "/Music/Field Recording.flac"])]],
            wrong: [[0.05, () => T().openHere([stage.home + "/Movies/empty.mp4"])]],
            faded: [opens, waits, [1, () => { T().resting = true }]],
            "record-film": [[0.05, () => photon.recorder.prepare("film")]],
            "record-film-runs": [[0.05, () => photon.recorder.prepare("film")], [0.5, () => { photon.recorder.set("countdown", 0) }], [0.7, () => photon.recorder.start()]],
            "record-sound": [[0.05, () => photon.recorder.prepare("sound")], [0.5, () => { photon.recorder.set("countdown", 0) }], [0.7, () => photon.recorder.start()]],
            "record-screen": [[0.05, () => photon.recorder.prepare("screen")]]
        }
        return (lists[stage.play] || []).slice()
    }

    AppFrame {
        id: rim
        anchors.fill: parent
        look: scene.look
        title: scene.records ? (photon.recorder.kind === "film" ? "New Film" : photon.recorder.kind === "sound" ? "New Sound" : "New Screen Recording") : scene.player.title + (scene.player.cutter.unsaved ? " — Edited" : "")
        sideWidth: 232
        sideShown: !scene.records && scene.theatre && scene.theatre.playlist
        sidebar: Loader { anchors.fill: parent; active: !scene.records; sourceComponent: Playlist { id: list; look: scene.look; theatre: scene.theatre; Component.onCompleted: scene.drawer = list } }
        Loader { id: play; anchors.fill: parent; active: !scene.records; focus: true; sourceComponent: Theatre { focus: true; look: scene.look; frame: rim; player: scene.player; app: photon } }
        Loader { anchors.fill: parent; active: scene.records; sourceComponent: Studio { look: scene.look; frame: rim; app: photon } }
    }
    property var drawer: null
}
