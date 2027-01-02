pragma ComponentBehavior: Bound
import QtQuick
import org.dynos.quantum
import "../../shell/kit"
import "../../shell/look"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "PaneMenu.js" as PaneMenu
import "serial.js" as Serial
import "themes.js" as Themes

// One pane: the page of a terminal and what moves on it.
Item {
    id: pane
    required property var room
    required property var tab
    property Session session: null
    property alias term: term
    readonly property int serial: Serial.next()
    readonly property var set: tab.profile ? room.app.settings.forProfile(tab.profile) : room.settings
    readonly property var theme: Themes.find(set.theme, desk.dark)
    readonly property bool active: tab.active === pane
    property bool trusted: false          // its programs may write into the clipboard
    property double lastNote: 0

    function take() { if (visible) term.forceActiveFocus() }
    function leave() { if (session) session.leave() }
    function describe(alive) {
        const s = session, what = { folder: s.here(), command: command }
        if (alive) { session = null; what.session = s }
        return what
    }
    property var command: []              // instead of the shell
    readonly property string folder: session ? session.folder : ""
    onFolderChanged: room.app.save()
    function copy(text) { desk.copy(text); take() }

    function paste(text) {
        if (!text) return
        const lines = text.replace(/\n+$/, "").split("\n").length
        const go = () => { session.paste(text); tab.pasted(pane, text); take() }
        if (!room.settings.guard || lines < 2 || term.full) return go()
        room.ask.put({ title: "Paste " + lines + " lines?", text: text, yes: "Paste", then: go })
    }
    function glide(to) { if (to >= 0) scroller.glideTo(to) }
    function clear() { desk.amount > 0 && !term.full && scroller.view.contentY >= scroller.most - 1 ? fall.begin() : session.clear() }
    function unfold(row) { opening.row = row; opening.jump(0); opening.goal = 1 }

    Connections {
        target: pane.session
        function onOutput() { if (!pane.tab.current) pane.tab.news = Math.max(1, pane.tab.news) }
        function onRang() { nudge.kick(Newton.jumpTo(5) * desk.amount) }
        function onFinished(command, exit, seconds) {
            if (pane.tab.current && pane.room.active) return
            if (exit > 0 && !pane.tab.current) pane.tab.news = 2
            if (seconds >= 10) host.notify(command.split("\n")[0].slice(0, 80), (exit > 0 ? "Failed with " + exit + " after " : "Finished after ") + pane.time(seconds), pane.serial)
        }
        function onAnnounced(title, body) {
            const now = Date.now()
            if (pane.active && pane.room.active || now - pane.lastNote < 1000) return // one that shouts is heard once a second
            pane.lastNote = now
            host.notify(title || pane.session.title, body, pane.serial)
        }
        function onClipboardWanted(text) {
            if (pane.trusted) return desk.copy(text)
            if (!pane.active || !pane.room.active || pane.room.ask.there) return
            pane.room.ask.put({ title: "Let “" + (pane.session.program || pane.session.title) + "” write to the clipboard?", text: text, yes: "Allow", then: () => { pane.trusted = true; desk.copy(text) } })
        }
        function onEnded() { if (pane.session.failure === "" && pane.session.status === 0) Qt.callLater(pane.tab.close, pane) }
    }
    function time(s) { return s < 60 ? Math.round(s) + " s" : s < 3600 ? Math.floor(s / 60) + " min " + Math.round(s % 60) + " s" : Math.floor(s / 3600) + " h " + Math.round(s % 3600 / 60) + " min" }

    // A new pane opens like a sheet of gel, from the line where it was cut. Its letters have their place at once.
    Body { id: opening; property bool row: true; size: 300; material: Newton.GEL; fine: 0.002; goal: 1 }
    Body { id: nudge; size: Math.max(60, pane.width / 2); material: Newton.GLASS } // of the bell
    Item {
        anchors.fill: parent
        opacity: pane.active || pane.tab.count < 2 ? 1 : 0.55
        Behavior on opacity { NumberAnimation { duration: 120 } }
        transform: [
            Scale { xScale: opening.row ? Math.max(0, opening.value) : 1; yScale: opening.row ? 1 : Math.max(0, opening.value) },
            Translate { x: nudge.value }
        ]
        Heat { anchors.fill: parent; active: pane.set.warmth && pane.visible; load: pane.session ? pane.session.load : 0; tint: pane.theme.text }

        Term {
            id: term
            anchors.fill: parent
            focus: true
            session: pane.session
            family: pane.set.family
            size: pane.set.size
            spacing: pane.set.spacing
            theme: pane.theme
            shape: pane.set.shape
            blinking: pane.set.blink
            pad: pane.room.pad
            onActiveFocusChanged: if (activeFocus) pane.tab.active = pane
            onTyped: bytes => pane.tab.typed(pane, bytes)
            onPasteWanted: text => pane.paste(text)
            onPositionChanged: if (Math.abs(flick.contentY - position) > 0.01) flick.contentY = position
            onOpened: (kind, text, row) => desk.open(kind === "file" ? "file://" + encodeURI(text).replace(/#/g, "%23").replace(/\?/g, "%3F") : text)
            onMenuWanted: (x, y, kind, text) => pane.room.menu.put(term.mapToItem(pane.room, x, y), PaneMenu.items(pane, kind, text))
            onGoalChanged: fly => {
                const to = Qt.point(goal.x, goal.y)
                if (!fly || desk.amount === 0) { across.jump(to.x); down.jump(to.y); cursorAt = to; cursorPull = Qt.point(0, 0) }
                else { across.goal = to.x; down.goal = to.y }
            }
            Keys.onPressed: e => {        // what the shell has no use for
                const page = term.height - 2 * term.cell.height
                if (e.key === Qt.Key_PageUp) pane.glide(Math.max(0, term.position - page))
                else if (e.key === Qt.Key_PageDown) pane.glide(term.position + page)
                else if (e.key === Qt.Key_Home) pane.glide(0)
                else if (e.key === Qt.Key_End) pane.glide(term.limit)
                else e.accepted = false
            }
        }

        // The cursor is a drop. On a long way it flies, and is drawn out along it by its speed.
        Body { id: across; size: 22; material: Newton.GLASS; onValueChanged: drop.set() }
        Body { id: down; size: 22; material: Newton.GLASS; onValueChanged: drop.set() }
        QtObject {
            id: drop
            function set() {
                if (!across.moving && !down.moving) { term.cursorAt = Qt.point(across.goal, down.goal); term.cursorPull = Qt.point(0, 0); return }
                const v = Math.hypot(across.speed, down.speed), natural = Newton.springOf(across.size, across.material).omega * term.cell.height
                const tall = Newton.squash(v / natural * 0.12 * desk.amount).tall
                term.cursorAt = Qt.point(across.value, down.value)
                term.cursorPull = v > 1 ? Qt.point(across.speed / v * tall, down.speed / v * tall) : Qt.point(0, 0)
            }
        }

        // The kit scrolls a Flickable with weight; this one has nothing in it, and the page goes where it goes.
        Flickable {
            id: flick
            anchors.fill: parent
            interactive: false
            contentHeight: height + term.limit
            onContentYChanged: if (Math.abs(contentY - term.position) > 0.01) term.position = contentY
        }
        Scroller { id: scroller; anchors.fill: parent; view: flick; edged: false; enabled: !term.wheel; visible: !term.full }

        Repeater {
            model: term.pictures
            Portrait {
                required property var modelData
                picture: modelData
                cell: term.cell
                ink: pane.theme.text
                ground: pane.theme.ground
                font: pane.room.look.font
                still: desk.amount === 0
                x: term.pad + term.gutter
                y: term.pad + modelData.row * term.cell.height - term.position
                visible: y > -height && y < term.height
            }
        }

        // Beside each prompt a mark: how the command ended. A click folds what it said.
        Repeater {
            model: term.marks
            Item {
                id: mark
                required property var modelData
                readonly property bool failed: modelData.done && modelData.exit > 0
                x: 0
                width: term.pad + term.gutter - 2
                y: term.pad + modelData.row * term.cell.height - term.position
                height: term.cell.height
                visible: modelData.ran && y > -height && y < term.height - term.pad
                Rectangle {
                    anchors { right: parent.right; rightMargin: 4; verticalCenter: parent.verticalCenter }
                    width: 5
                    height: mark.modelData.folded ? 11 : 5
                    radius: 2.5
                    color: mark.failed ? pane.theme.named[1] : pane.theme.text
                    opacity: mark.failed ? 1 : over.hovered ? 0.8 : mark.modelData.done ? 0.28 : 0.6
                    transform: Translate { x: shake.value }
                }
                Body { id: shake; size: 14; material: Newton.RUBBER }
                Component.onCompleted: if (failed && Date.now() - pane.failedAt < 300) shake.kick(Newton.jumpTo(1.5) * desk.amount)
                HoverHandler { id: over; enabled: mark.modelData.foldable }
                TapHandler { onTapped: if (mark.modelData.foldable) term.fold(mark.modelData.line) }
            }
        }
        Connections { target: pane.session; function onFinished(command, exit) { if (exit > 0) pane.failedAt = Date.now() } }

        Fall { id: fall; anchors.fill: parent; term: term; onReady: pane.session.clear() }
    }
    property double failedAt: 0

    Rectangle {                           // the shell is gone, but not in peace
        id: over_
        visible: pane.session !== null && (pane.session.failure !== "" || !pane.session.running && pane.session.status > 0)
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 12 }
        width: Math.min(pane.width - 24, last.implicitWidth + 24)
        height: 44
        radius: 22
        color: Qt.tint(pane.theme.ground, pane.room.look.hover)
        Row {
            id: last
            anchors.centerIn: parent
            spacing: 8
            Text { anchors.verticalCenter: parent.verticalCenter; textFormat: Text.PlainText; text: pane.session ? pane.session.failure || "Ended with " + pane.session.status : ""; color: pane.room.look.text; font { family: pane.room.look.font; pixelSize: 13 } }
            GlassButton { flat: true; look: pane.room.look; text: "Again"; onClicked: { const s = pane.session; pane.session = host.open(pane.command, s.here()); s.leave(); pane.take() } }
            GlassButton { flat: true; look: pane.room.look; text: "Close"; onClicked: pane.tab.close(pane) }
        }
    }

    DropArea {
        anchors.fill: parent
        onDropped: drop => {
            pane.tab.activate(pane.serial)
            if (drop.hasUrls) pane.session.paste(host.quoted(drop.urls)); else if (drop.hasText) pane.paste(drop.text)
        }
    }
}
