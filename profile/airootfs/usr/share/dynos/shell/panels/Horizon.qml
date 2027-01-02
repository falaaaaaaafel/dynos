import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Wayland
import "../horizon"
import "Actions.js" as Actions
import "Reach.js" as Reach
import "Under.js" as Under

// Horizon, exactly in the middle of the screen: all apps, and whatever else is asked for. The view draws, dynos-horizon thinks, and
// here is done what was chosen. That program runs from the moment it is opened until two minutes after: nothing is left of it then.
Scope {
    id: scope
    required property var desk
    property bool open: false
    readonly property var whole: desk.screen ? { width: desk.screen.width, height: desk.screen.height } : { width: 1440, height: 900 }
    readonly property rect rest: { const w = Math.min(view.implicitWidth, whole.width - 80), h = Math.min(view.implicitHeight, whole.height - 160); return Qt.rect(Math.round((whole.width - w) / 2), Math.round((whole.height - h) / 2), w, h) }
    readonly property var area: Reach.panel({ left: rest.x, top: rest.y, right: rest.x + rest.width, bottom: rest.y + rest.height }, whole) // of the screen

    function toggle() { if (open) close(); else show() }
    // The icons are made once, and again only when there is another app: whoever opens it does not wait for them.
    property string known: ""
    function read() {
        const all = desk.apps.all.map(e => ({ id: e.id, name: e.name, source: desk.apps.iconOf(e.id), plate: !desk.apps.ours(e.id), about: [e.genericName, e.comment, ...e.keywords].join(" "), kind: [...e.categories].join(";") })), now = JSON.stringify(all)
        if (now !== known) { known = now; view.apps = all }
    }
    Timer { running: true; interval: 4000; onTriggered: scope.read() }
    function show() {
        read()
        tellAll()
        view.morph.drop()                 // one that is still on its way back begins anew
        open = true
        view.opened()
    }
    function close() { open = false }
    function menuAt(x, y) { return Under.open(view, x - rest.x, y - rest.y) } // on the screen
    function find(words) { view.search.text = words }

    // ---- what thinks ------------------------------------------------------------------------------
    property var waiting: []              // said before it listens
    property int number: 0
    property int fell: 0
    function say(what) { const line = JSON.stringify(what) + "\n"; if (mind.running && listens) mind.write(line); else { waiting.push(line); mind.running = true } }
    property bool listens: false
    function tellAll() {
        const apps = desk.apps, wm = desk.compositor, pictures = {}, things = []
        for (const a of view.apps) { pictures["app:" + a.id] = a; things.push({ id: "app:" + a.id, kind: "app", title: a.name, note: "", words: a.about, on: apps.running.includes(a.id) }) }
        for (const w of wm.windows) {
            const id = apps.idOf(w)
            pictures["window:" + w.address] = { source: apps.iconOf(id), plate: !apps.ours(id) }
            things.push({ id: "window:" + w.address, kind: "window", title: w.title || apps.nameOf(id), note: apps.nameOf(id), words: "", on: true })
        }
        for (const a of Actions.ALL) things.push({ id: "do:" + a[0], kind: "do", title: a[1], note: "", words: a[3], on: false })
        view.pictures = pictures
        say({ do: "know", things: things })
    }
    readonly property var signs: Object.assign({}, ...Actions.ALL.map(a => ({ ["do:" + a[0]]: a[2] })))
    Process {
        id: mind
        command: ["dynos-horizon"]
        stdinEnabled: true
        onStarted: { scope.listens = true; for (const line of scope.waiting.splice(0)) write(line) }
        onExited: code => {
            scope.listens = false
            if (!scope.open || ++scope.fell > 3) return
            scope.tellAll()               // it fell over what was typed: it comes back, and is asked again
            view.asked(view.search.text, view.only)
        }
        stdout: SplitParser {
            onRead: line => {
                let said
                try { said = JSON.parse(line) } catch (e) { return }
                if (said.ready !== undefined) { if (scope.open && view.search.text !== "" && !view.run || view.only === "file" || view.only === "folder") view.asked(view.search.text, view.only) }
                else if (said.run) { if (view.run && view.run.q === said.run.q) view.run = said.run }
                else if (said.n === scope.number) view.tell(said.q, scope.kind, said.answer, said.hits.map(h => h.glyph || !scope.signs[h.id] ? h : Object.assign(h, { glyph: scope.signs[h.id] })))
            }
        }
    }
    property string kind: ""
    Timer { interval: 120000; running: mind.running && !scope.open; onTriggered: { scope.fell = 0; mind.running = false } }

    // ---- the beginning of the file that is chosen, once one stays on it ------------------------------
    readonly property var legible: /\.(txt|md|log|tex|csv|tsv|js|ts|py|c|h|cpp|hpp|rs|go|java|kt|sh|zsh|html|css|json|xml|ya?ml|toml|lua|qml|sql|php|rb|ini|conf|cfg|diff|patch|service)$/i
    property string wanted: ""
    Timer { id: still; interval: 90; onTriggered: { reader.command = ["head", "-c", "3000", "--", scope.wanted]; reader.running = true } }
    Process { id: reader; stdout: StdioCollector { onStreamFinished: if (view.hit && view.hit.path === reader.command[4]) view.peek = text } }

    // ---- what was chosen --------------------------------------------------------------------------
    function start(...command) { Quickshell.execDetached(command) }
    function copy(text) { start("wl-copy", "--", text) }
    // Into the app in front, when it has the keyboard again.
    Timer { id: wait; interval: 160; onTriggered: typed.running = true }
    Process { id: typed }
    Timer { id: paste; interval: 160; onTriggered: scope.desk.compositor.press("super+v") }
    function openFile(path, folder) { desk.apps.run([folder && !path.endsWith(".app") ? "dynos-vault" : "xdg-open", path]) }
    function act(what) {
        const at = what.indexOf(":"), verb = at < 0 ? what : what.slice(0, at), rest = what.slice(at + 1)
        if (at < 0) desk.act[what]()
        else if (verb === "ask") desk.act.ask(rest)
        else if (verb === "island") desk.dynoshell(...rest.split(" "))
        else if (verb === "place") desk.act.place(...rest.split(",").map(Number))
        else if (verb === "run") start(...rest.split(" "))
    }
    function perform(id) { const one = Actions.find(id); if (one) act(one[4]) }
    function choose(hit, how) {
        const at = hit.id.indexOf(":"), sort = hit.id.slice(0, at), rest = hit.id.slice(at + 1)
        if (hit.kind !== "answer" && hit.kind !== "web" && hit.kind !== "run" && sort !== "remind") say({ do: "used", id: hit.id, q: view.search.text })
        if (hit.kind === "run" && how === "open") { view.run = { q: rest, text: "", done: false, code: 0 }; say({ do: "run", q: rest }); return }
        close()
        if (how === "copy" || hit.kind === "answer") return hit.kind === "clip" ? say({ do: "clip", id: rest }) : copy(hit.kind === "answer" ? hit.value : hit.path || hit.sign || (sort === "web" || sort === "run" ? rest : hit.title))
        if (how === "reveal") return hit.kind === "run" ? desk.apps.run(["dynos-quantum", "-e", "sh", "-c", rest + "; exec \"${SHELL:-bash}\""]) : openFile(hit.path.replace(/\/[^/]*$/, "") || "/", true)
        switch (sort) {
        case "app": return desk.apps.open(rest)
        case "window": return desk.compositor.raise(rest)
        case "file": return openFile(hit.path, hit.kind === "folder")
        case "page": return desk.act.settings(rest.split("/")[0])
        case "sign": typed.command = ["wtype", "--", rest]; return wait.restart()
        case "clip": say({ do: "clip", id: rest }); return paste.restart()
        case "web": return start("xdg-open", rest)
        case "ask": return start("dynio", "ask", rest)
        case "timer": return desk.dynoshell("clock", "timer", rest)
        case "note": return desk.dynoshell("tools", "jot", rest)
        case "remind": { const [moment, every, ...what] = rest.split("|"); return desk.dynoshell("time", "remind", moment, every, what.join("|")) }
        case "volume": return start("wpctl", "set-volume", "@DEFAULT_AUDIO_SINK@", rest + "%")
        case "brightness": return start("brightnessctl", "--class=backlight", "set", Math.max(1, rest) + "%")
        case "quit": return desk.apps.quit(rest)
        case "hide": return desk.apps.hide(rest)
        case "do": return perform(rest)
        }
    }

    Beside {
        screen: scope.desk.screen
        visible: scope.open
        hole: Qt.rect(scope.area.x, scope.area.y, scope.area.width, scope.area.height)
        WlrLayershell.namespace: "dynos-apps-beside"
        onClicked: scope.close()
    }
    Stage {
        id: panel
        screen: scope.desk.screen
        area: scope.area
        open: scope.open
        there: view.there
        keys: scope.open && !scope.desk.menus.open
        WlrLayershell.namespace: "dynos-apps"
        BackgroundEffect.blurRegion: GlassArea { pane: view.pane }

        MouseArea { anchors.fill: parent; acceptedButtons: Qt.AllButtons; onPressed: scope.close() }
        HorizonView {
            id: view
            x: scope.rest.x - scope.area.x
            y: scope.rest.y - scope.area.y
            width: scope.rest.width
            height: scope.rest.height
            open: scope.open
            from: Qt.point(scope.whole.width / 2 - scope.rest.x, scope.whole.height / 2 - scope.rest.y)
            look: scope.desk.look
            MouseArea { anchors.fill: parent; z: -1 } // a click on the pane is not one beside it
            onAsked: (words, only) => { if (!scope.open && words) return; scope.kind = only; scope.say({ do: "find", n: ++scope.number, q: words, only: only }) }
            onLooked: hit => { view.peek = ""; still.stop(); if (hit && hit.kind === "file" && hit.size < 5e7 && scope.legible.test(hit.path)) { scope.wanted = hit.path; still.restart() } }
            onStopped: scope.say({ do: "stop" })
            onChosen: (hit, how) => scope.choose(hit, how)
            onCancelled: scope.close()
            onMenuWanted: (id, x, y) => {
                const kept = scope.desk.settings.kept, pinned = kept.pinned.includes(id)
                scope.desk.menus.screen = panel.screen
                const entry = scope.desk.apps.entryOf(id), offers = entry ? [...entry.actions].map(a => ({ name: a.name, command: [...a.command], folder: entry.workingDirectory })) : [] // what the app itself offers, as a new window, or its removal
                scope.desk.menus.show("apps", [
                    { label: "Open", run: () => { scope.close(); scope.desk.apps.open(id) } }, { line: true },
                    ...offers.map(a => ({ label: a.name, run: () => { scope.close(); scope.desk.apps.run(a.command, a.folder) } })), ...(offers.length ? [{ line: true }] : []),
                    { label: pinned ? "Remove from Dock" : "Keep in Dock", run: () => kept.pinned = pinned ? kept.pinned.filter(p => p !== id) : [...kept.pinned, id] }], { x: x + scope.area.x, y: y + scope.area.y })
            }
        }
    }
}
