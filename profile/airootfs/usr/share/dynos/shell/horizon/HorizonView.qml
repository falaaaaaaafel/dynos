pragma ComponentBehavior: Bound
import QtQuick
import "../dock/Stack.js" as Stack
import "../kit"
import "../look"
import "../look/Corner.js" as Corner
import "Rows.js" as Rows

// Horizon: as far as one can see from here. With nothing typed it is all the apps, and what one usually wants at this time of the day.
// What is typed is found or worked out by dynos-horizon (panels/Horizon.qml asks it); this only draws and chooses.
MorphPane {
    id: view
    property var apps: []                 // [{ id, name, source, plate, kind: "Office;…" }]
    property var pictures: ({})           // id of a hit: { source, plate }
    property var usual: []                // hits, before anything is typed
    property var hits: []
    property var answer: null
    property string told: ""              // for which words (and which kind) they are
    property var run: null                // { q, text, done, code }: a command that was started here
    property string peek: ""              // the beginning of the file that is chosen, if it is text
    property string only: ""
    property string sort: ""
    property bool command: false          // ⌘ is held: the first nine say their number
    readonly property alias search: search.input
    signal asked(string words, string only)
    signal chosen(var hit, string how)    // "open", "reveal", "copy"
    signal looked(var hit)
    signal menuWanted(string id, real x, real y)
    signal stopped()
    signal cancelled()

    readonly property string words: search.text.trim()
    readonly property string wanted: only + "\n" + search.text
    readonly property bool signs: only === "sign" || /^\s*:/.test(search.text)
    readonly property bool atHome: !words && (only === "" || only === "app")
    readonly property var shelf: atHome ? home : signs ? faces.item : list
    readonly property var rows: shelf ? shelf.rows : []
    property int current: -1
    readonly property var hit: rows[current] && rows[current].row !== "head" ? rows[current] : null
    onHitChanged: if (!atHome && !signs) looked(hit)
    onWantedChanged: {                    // what depends on it may not know yet: it is looked at here
        const typed = search.text.trim() !== ""
        run = null
        if (typed || only !== "app") asked(search.text, only)
        if (!typed && (only === "" || only === "app")) { current = -1; answer = null; hits = []; home.rewind() }
    }

    // The answer to what was typed. Where somebody already went down the list, the same one stays chosen.
    property bool hurried: false
    function tell(words, only, answer, hits) {
        if (only + "\n" + words !== wanted) return
        const before = hit ? hit.id : "", again = told === wanted
        if (!words.trim() && only === "") { usual = hits; told = wanted; return }
        view.answer = answer
        view.hits = hits
        told = wanted
        const same = again ? rows.findIndex(r => r.id === before) : -1
        current = same >= 0 ? same : Rows.first(rows)
        if (!again && shelf) shelf.rewind()
        if (hurried) { hurried = false; choose("open") }
    }
    function opened() { search.text = ""; only = ""; sort = ""; current = -1; run = null; hurried = false; command = false; home.rewind(); asked("", ""); search.input.forceActiveFocus() }
    function choose(how) {
        if (told !== wanted && !atHome) { hurried = how === "open"; return } // faster than the answer: it is for what is typed now
        const one = hit || (atHome && words === "" ? null : rows[Rows.first(rows)])
        if (one && Rows.doings(one).some(d => d[2] === how)) chosen(one, how)
    }
    function move(dx, dy) { current = Rows.next(rows, current, dx, dy); shelf.show(current) }
    function back() {
        if (run) { if (!run.done) stopped(); run = null }
        else if (search.text !== "") search.text = ""
        else if (only !== "") only = ""
        else cancelled()
    }

    implicitWidth: 788
    implicitHeight: 560
    corner: Corner.around(search.height / 2, 18)

    SearchField {
        id: search
        x: 18
        y: 18
        width: parent.width - 36
        height: 40
        keeps: true
        look: view.look.ground ? view.look : flat
        hint: "Search, calculate, or > for a command"
        onSubmitted: view.choose("open")
        onCancelled: view.back()
        input.font.pixelSize: 16
        before: hand
    }
    Item {
        id: hand
        Keys.onPressed: e => {
            const held = e.modifiers & (Qt.MetaModifier | Qt.ControlModifier), list = !view.atHome && !view.signs
            if (e.key === Qt.Key_Meta || e.key === Qt.Key_Super_L || e.key === Qt.Key_Super_R) { view.command = true; return }
            e.accepted = true
            if (held && (e.key === Qt.Key_Return || e.key === Qt.Key_Enter)) view.choose("reveal")
            else if (held && e.key === Qt.Key_C && !search.input.selectedText) view.choose("copy")
            else if (held && e.key >= Qt.Key_1 && e.key <= Qt.Key_9) {
                const one = view.rows.filter(r => r.row !== "head")[e.key - Qt.Key_1]
                if (one) view.chosen(one, "open")
            }
            else if (held) e.accepted = false
            else if (e.key === Qt.Key_Down) view.move(0, 1)
            else if (e.key === Qt.Key_Up) view.move(0, -1)
            else if (!list && view.current >= 0 && e.key === Qt.Key_Left) view.move(-1, 0)
            else if (!list && view.current >= 0 && e.key === Qt.Key_Right) view.move(1, 0)
            else if (e.key === Qt.Key_Tab) { if (view.hit && view.hit.title && view.hit.kind !== "web") search.text = (view.hit.kind === "run" ? "> " : "") + (view.hit.kind === "answer" ? view.hit.value : view.hit.title) }
            else e.accepted = false
        }
        Keys.onReleased: e => { if (e.key === Qt.Key_Meta || e.key === Qt.Key_Super_L || e.key === Qt.Key_Super_R) view.command = false; e.accepted = false }
    }
    Look { id: flat; dark: view.look.dark; accent: view.look.accent; solid: true } // the pane has the glass already

    component Chips: Row {
        id: chips
        property var all: []
        property string now: ""
        property bool small: false
        signal picked(string what)
        spacing: small ? 2 : 6
        Repeater {
            model: chips.all
            Rectangle {
                id: chip
                required property var modelData
                readonly property bool on: chips.now === modelData[0]
                width: label.implicitWidth + (chips.small ? 16 : 24)
                height: chips.small ? 22 : 26
                radius: Corner.capsule(height)
                color: on ? chips.small ? view.look.hover : view.look.accent : hover.hovered ? view.look.hover : "transparent"
                Text { id: label; anchors.centerIn: parent; text: chip.modelData[1]; color: chip.on && !chips.small ? "#ffffff" : chip.on || !chips.small ? view.look.text : view.look.quiet; font { family: view.look.font; pixelSize: chips.small ? 12 : 13; weight: Font.Medium } }
                HoverHandler { id: hover }
                TapHandler { onTapped: chips.picked(chip.modelData[0]) }
            }
        }
    }
    Chips { id: kinds; x: 18; y: search.y + search.height + 12; all: Rows.KINDS; now: view.only; onPicked: what => { view.sort = ""; view.only = what } }
    Chips { id: sorts; x: 18; y: kinds.y + kinds.height + 8; small: true; visible: view.atHome && view.only === "app"; all: Rows.SORTS.filter(s => view.apps.some(a => Rows.fits(a, s[0]))); now: view.sort; onPicked: what => { view.sort = what; view.current = -1; home.rewind() } }

    Item {
        id: body
        x: 18
        y: kinds.y + kinds.height + 12 + (sorts.visible ? sorts.height + 8 : 0)
        width: parent.width - 36
        height: parent.height - y - 14
        readonly property real side: 264

        component Head: Text { x: 8; anchors { bottom: parent ? parent.bottom : undefined; bottomMargin: 6 } color: view.look.quiet; textFormat: Text.PlainText; font { family: view.look.font; pixelSize: 11; weight: Font.DemiBold } }

        // ---- the apps ---------------------------------------------------------------------
        Shelf {
            id: home
            anchors.fill: parent
            visible: view.atHome
            current: view.atHome ? view.current : -1
            readonly property var cells: view.apps.map(a => ({ id: "app:" + a.id, kind: "app", title: a.name, app: a }))
            rows: {
                const often = view.only ? [] : view.usual.map(h => cells.find(c => c.id === h.id)).filter(c => c).slice(0, 7)
                return Rows.board([["Suggested", often], [often.length ? "All Apps" : "", cells.filter(c => Rows.fits(c.app, view.sort))]], width, 104, 112)
            }
            piece: Item {
                id: cell
                property var row
                property int index
                property bool lit
                readonly property bool app: !!row && row.row === "cell"
                Head { visible: !cell.app; text: cell.app || !cell.row ? "" : cell.row.title }
                Rectangle { anchors { fill: parent; margins: 3 } radius: Corner.free(height); color: view.look.hover; visible: cell.app && (cell.lit || over.hovered) }
                Column {
                    visible: cell.app
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: 12
                    spacing: 6
                    AppIcon {
                        anchors.horizontalCenter: parent.horizontalCenter
                        width: 64
                        height: 64
                        opacity: press.pressed ? 0.7 : 1
                        source: cell.app ? cell.row.app.source : ""
                        plate: cell.app && !!cell.row.app.plate
                        dark: view.look.dark
                    }
                    Text { width: cell.width - 14; horizontalAlignment: Text.AlignHCenter; elide: Text.ElideRight; textFormat: Text.PlainText; text: cell.app ? cell.row.title : ""; color: view.look.text; font { family: view.look.font; pixelSize: 12 } }
                }
                HoverHandler { id: over; enabled: cell.app }
                TapHandler { id: press; enabled: cell.app; acceptedButtons: Qt.LeftButton; onTapped: view.chosen(cell.row, "open") }
                TapHandler { enabled: cell.app; acceptedButtons: Qt.RightButton; onTapped: at => cell.menuHere(at.position.x, at.position.y) }
                function menuHere(x, y) { if (!app) return; const p = mapToItem(null, x, y); view.menuWanted(row.app.id, p.x, p.y) }
            }
        }

        // ---- emoji ------------------------------------------------------------------------
        Loader {
            id: faces
            anchors.fill: parent
            active: view.signs && view.open || visible
            visible: view.signs && !view.run
            sourceComponent: Shelf {
                current: view.signs ? view.current : -1
                rows: Rows.board([["", view.signs ? view.hits.filter(h => h.kind === "sign") : []]], width, 56, 56)
                piece: Item {
                    id: face
                    property var row
                    property int index
                    property bool lit
                    Rectangle { anchors { fill: parent; margins: 2 } radius: Corner.free(height); color: view.look.hover; visible: face.lit || on.hovered }
                    Text { anchors.centerIn: parent; text: face.row ? face.row.sign : ""; renderType: Text.NativeRendering; font.pixelSize: 30 }
                    HoverHandler { id: on; onHoveredChanged: if (hovered) view.current = face.index }
                    TapHandler { onTapped: view.chosen(face.row, "open") }
                }
            }
        }

        // ---- what was found ---------------------------------------------------------------
        Shelf {
            id: list
            width: parent.width - body.side - 16
            height: parent.height
            visible: !view.atHome && !view.signs && !view.run
            current: visible ? view.current : -1
            rows: view.signs ? [] : Rows.list(view.answer, view.hits, width)
            piece: Item {
                id: line
                property var row
                property int index
                property bool lit
                readonly property string kind: row ? row.row : ""
                readonly property color ink: lit ? "#ffffff" : view.look.text
                readonly property color faint: lit ? Qt.rgba(1, 1, 1, 0.75) : view.look.quiet
                Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } radius: Corner.free(40); color: line.lit ? view.look.accent : view.look.hover; visible: line.kind !== "head" && (line.lit || on.hovered) }
                Head { visible: line.kind === "head"; text: visible ? line.row.title : "" }

                Column {
                    visible: line.kind === "answer"
                    x: 14
                    width: parent.width - 28
                    anchors.verticalCenter: parent.verticalCenter
                    spacing: 2
                    Text { width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: line.kind === "answer" ? line.row.note : ""; color: line.faint; font { family: view.look.font; pixelSize: 12 } }
                    Text { width: parent.width; elide: Text.ElideRight; fontSizeMode: Text.HorizontalFit; minimumPixelSize: 17; textFormat: Text.PlainText; text: line.kind === "answer" ? line.row.title : ""; color: line.ink; font { family: view.look.font; pixelSize: 30; weight: Font.DemiBold; features: ({ "tnum": 1 }) } }
                }

                Item {
                    visible: line.kind === "hit"
                    anchors.fill: parent
                    Picture { id: mark; x: 8; anchors.verticalCenter: parent.verticalCenter; size: 28; of: line.kind === "hit" ? line.row : null; ink: line.ink }
                    Text {
                        id: name
                        anchors { left: mark.right; leftMargin: 10; verticalCenter: parent.verticalCenter }
                        width: Math.min(implicitWidth, line.width - 46 - 12 - (note.text ? 90 : 0))
                        elide: line.kind === "hit" && line.row.kind === "file" ? Text.ElideMiddle : Text.ElideRight
                        maximumLineCount: 1
                        textFormat: Text.PlainText
                        text: line.kind === "hit" ? line.row.title.replace(/\s+/g, " ") : ""
                        color: line.ink
                        font { family: view.look.font; pixelSize: 14 }
                    }
                    Text {
                        id: note
                        anchors { left: name.right; leftMargin: 10; right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        readonly property int number: view.command ? view.rows.slice(0, line.index).filter(r => r.row !== "head").length + 1 : 10
                        horizontalAlignment: Text.AlignRight
                        elide: Text.ElideLeft
                        textFormat: Text.PlainText
                        text: number < 10 ? "⌘" + number : line.kind === "hit" ? line.row.note : ""
                        color: line.faint
                        font { family: view.look.font; pixelSize: 12 }
                    }
                }
                HoverHandler { id: on; enabled: line.kind !== "head" }
                TapHandler { enabled: line.kind !== "head"; acceptedButtons: Qt.LeftButton; onTapped: { view.current = line.index; view.choose("open") } }
                TapHandler { enabled: line.kind === "hit"; acceptedButtons: Qt.RightButton; onTapped: at => line.menuHere(at.position.x, at.position.y) }
                function menuHere(x, y) { if (kind !== "hit") return; view.current = index; if (row.kind === "app") { const p = mapToItem(null, x, y); view.menuWanted(row.id.slice(4), p.x, p.y) } }
            }
        }

        // ---- and the one that is chosen ---------------------------------------------------
        Item {
            id: near
            x: parent.width - body.side
            width: body.side
            height: parent.height
            visible: list.visible && !!view.hit
            readonly property var hit: list.visible ? view.hit : null
            readonly property string text: !hit ? "" : hit.kind === "clip" ? hit.title : hit.path ? view.peek : ""
            Rectangle { width: 1; height: parent.height; color: view.look.line }
            Column {
                x: 16
                width: parent.width - 16
                spacing: 8
                Item { width: 1; height: near.text ? 0 : 20 }
                Picture { anchors.horizontalCenter: parent.horizontalCenter; visible: !near.text; size: 128; of: near.hit; ink: view.look.text }
                Text { width: parent.width; visible: !near.text || !!near.hit && near.hit.kind !== "clip"; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; maximumLineCount: 3; elide: Text.ElideRight; textFormat: Text.PlainText; text: near.hit && near.hit.kind !== "answer" ? near.hit.title : ""; color: view.look.text; font { family: view.look.font; pixelSize: 16; weight: Font.DemiBold } }
                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    wrapMode: Text.WrapAnywhere
                    maximumLineCount: 3
                    elide: Text.ElideMiddle
                    textFormat: Text.PlainText
                    visible: text !== ""
                    text: !near.hit || near.hit.kind === "answer" ? "" : near.hit.path ? near.hit.note + "\n" + (near.hit.kind === "file" ? Rows.size(near.hit.size) + ", " : "") + new Date(near.hit.changed * 1000).toLocaleString(Qt.locale("en_US"), "d MMM yyyy, hh:mm") : near.hit.note
                    color: view.look.quiet
                    font { family: view.look.font; pixelSize: 12 }
                }
                Text {
                    visible: near.text !== ""
                    width: parent.width
                    height: Math.min(implicitHeight, near.height - y - does.height - 16)
                    clip: true
                    wrapMode: Text.WrapAnywhere
                    textFormat: Text.PlainText
                    text: near.text.slice(0, 1600)
                    color: view.look.text
                    font { family: "JetBrains Mono"; pixelSize: 11 }
                }
            }
            Column {
                id: does
                x: 12
                width: parent.width - 12
                anchors.bottom: parent.bottom
                Repeater {
                    model: Rows.doings(near.hit)
                    Rectangle {
                        id: act
                        required property var modelData
                        width: does.width
                        height: 30
                        radius: Corner.free(height)
                        color: it.hovered ? view.look.hover : "transparent"
                        Text { x: 10; anchors.verticalCenter: parent.verticalCenter; text: act.modelData[0]; color: view.look.text; font { family: view.look.font; pixelSize: 13 } }
                        Text { anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } text: act.modelData[1]; color: view.look.quiet; font { family: view.look.font; pixelSize: 13 } }
                        HoverHandler { id: it }
                        TapHandler { onTapped: view.choose(act.modelData[2]) }
                    }
                }
            }
        }
        Text {
            anchors.centerIn: parent
            visible: !view.atHome && !view.run && view.told === view.wanted && !view.rows.length
            text: view.words ? /^\s*>/.test(search.text) ? "Type a command" : "Nothing found" : "Nothing here yet"
            color: view.look.quiet
            font { family: view.look.font; pixelSize: 15 }
        }

        // ---- a command, and what it says ---------------------------------------------------
        Item {
            anchors.fill: parent
            visible: !!view.run
            Text { id: what; x: 8; width: parent.width - state.width - 24; elide: Text.ElideRight; textFormat: Text.PlainText; text: view.run ? view.run.q : ""; color: view.look.text; font { family: "JetBrains Mono"; pixelSize: 13; weight: Font.DemiBold } }
            Text { id: state; anchors { right: parent.right; rightMargin: 8 } text: !view.run ? "" : !view.run.done ? "Running, Esc stops it" : view.run.code === 0 ? "Done" : "Ended with " + view.run.code; color: view.run && view.run.done && view.run.code !== 0 ? view.look.red : view.look.quiet; font { family: view.look.font; pixelSize: 12 } }
            Flickable {
                id: page
                y: 26
                width: parent.width
                height: parent.height - y
                clip: true
                contentHeight: output.implicitHeight
                TextEdit { id: output; x: 8; width: page.width - 16; readOnly: true; selectByMouse: true; activeFocusOnPress: false; wrapMode: TextEdit.WrapAnywhere; textFormat: TextEdit.PlainText; text: view.run ? view.run.text : ""; color: view.look.text; selectionColor: view.look.accent; font { family: "JetBrains Mono"; pixelSize: 12 } }
            }
            Scroller { anchors.fill: page; view: page }
        }
    }

    // What a hit looks like: the icon of its app, its file, its emoji, its colour, or a sign.
    component Picture: Item {
        id: shown
        property var of: null
        property real size: 28
        property color ink
        readonly property var known: of ? view.pictures[of.kind === "do" ? of.id.replace(/^(quit|hide):/, "app:") : of.id] || null : null
        width: size
        height: size
        Loader {
            anchors.centerIn: parent
            sourceComponent: !shown.of ? null : shown.known ? app : shown.of.path ? file : shown.of.sign || shown.of.swatch ? sign : glyph
        }
        Component { id: app; AppIcon { width: shown.size * 1.14; height: width; sharp: shown.size > 64 ? 256 : 64; source: shown.known ? shown.known.source : ""; plate: !!shown.known && shown.known.plate; dark: view.look.dark } }
        Component { id: file; FilePicture { look: view.look; size: shown.size; file: shown.of && shown.of.path ? Stack.fileOf(shown.of.title, "file://" + shown.of.path.split("/").map(encodeURIComponent).join("/"), shown.of.path, shown.of.kind === "folder", shown.of.changed) : null } }
        Component { id: sign; Item { Rectangle { anchors.centerIn: parent; visible: !!shown.of && !!shown.of.swatch; width: shown.size; height: width; radius: Corner.free(width); color: shown.of && shown.of.swatch || "transparent" } Text { anchors.centerIn: parent; text: shown.of && shown.of.sign || ""; renderType: Text.NativeRendering; font.pixelSize: shown.size * 0.8 } } }
        Component { id: glyph; Glyph { size: shown.size * (shown.size > 64 ? 0.5 : 0.68); line: shown.size > 64 ? 1.4 : 2; color: shown.ink; name: shown.of ? shown.of.glyph || ({ page: "settings", window: "app-window", run: "square-terminal", answer: ({ time: "clock", date: "calendar", unit: "ruler" })[shown.of.sort] || "sigma" })[shown.of.kind] || "zap" : "" } }
    }
}
