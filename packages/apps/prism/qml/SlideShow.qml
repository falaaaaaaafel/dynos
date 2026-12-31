pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look"

// One after another on black. The next one is drawn before it is its turn; the controls come when the pointer moves.
FocusScope {
    id: show_
    required property var look
    required property var space
    readonly property var folio: space.folio
    property bool playing: true
    property bool first: true             // which of the two sheets is in front
    property bool was: false              // the window was full before
    signal ended()
    readonly property Look night: Look { dark: true; accent: show_.look.accent; solid: true }
    function put(sheet, i) { sheet.leaf = folio.leafAt(i) }
    function step(by) {
        const n = folio.count, to = (folio.current + by + n) % n
        folio.current = to
        first = !first
        put(first ? one : two, to)
        if (wait.running) wait.restart()  // the full time for this one; while it is paused, nothing follows by itself
    }
    Component.onCompleted: { was = space.full; if (!was) space.fulled(); put(one, folio.current); forceActiveFocus(); space.setTable(false); hide.restart() }
    function end() { if (!was && space.full) space.fulled(); ended() }
    Keys.onPressed: e => {
        e.accepted = true
        if (e.key === Qt.Key_Escape) end()
        else if (e.key === Qt.Key_Right || e.key === Qt.Key_Down || e.key === Qt.Key_PageDown || e.key === Qt.Key_Return) step(1)
        else if (e.key === Qt.Key_Left || e.key === Qt.Key_Up || e.key === Qt.Key_PageUp) step(-1)
        else if (e.key === Qt.Key_Space) playing = !playing
    }
    Rectangle { anchors.fill: parent; color: "#000000" }
    component Sheet: SheetItem {
        readonly property var l: show_.folio ? show_.folio.leafFacts(leaf) : ({})
        readonly property real k: Math.min(show_.width / Math.max(1, l.wide || 1), show_.height / Math.max(1, l.high || 1), show_.folio && show_.folio.kind === "pdf" ? 100 : 2)
        folio: show_.folio
        anchors.centerIn: parent
        width: Math.max(1, (l.wide || 1) * k)
        height: Math.max(1, (l.high || 1) * k)
        Behavior on opacity { NumberAnimation { duration: 420; easing.type: Easing.InOutQuad } }
    }
    Sheet { id: one; opacity: show_.first ? 1 : 0 }
    Sheet { id: two; opacity: show_.first ? 0 : 1 }
    Timer { id: wait; interval: Math.max(1, show_.space.prefs.seconds) * 1000; repeat: true; running: show_.playing && show_.folio !== null && show_.folio.count > 1; onTriggered: show_.step(1) }
    MouseArea { anchors.fill: parent; hoverEnabled: true; cursorShape: bar.opacity > 0 ? Qt.ArrowCursor : Qt.BlankCursor; onPositionChanged: hide.restart(); onClicked: show_.step(1); onWheel: w => { w.accepted = true; if (!calm.running) { calm.start(); show_.step(w.angleDelta.y > 0 ? -1 : 1) } } }
    Timer { id: calm; interval: 260 }
    Timer { id: hide; interval: 2200 }
    Row {
        id: bar
        anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 28 }
        spacing: 6
        opacity: hide.running || over.hovered ? 1 : 0
        visible: opacity > 0
        Behavior on opacity { NumberAnimation { duration: 180 } }
        HoverHandler { id: over }
        GlassButton { look: show_.night; glyph: "chevron-left"; hint: "Previous"; onClicked: show_.step(-1) }
        GlassButton { look: show_.night; glyph: show_.playing ? "pause" : "play"; hint: show_.playing ? "Pause" : "Play"; onClicked: show_.playing = !show_.playing }
        GlassButton { look: show_.night; glyph: "chevron-right"; hint: "Next"; onClicked: show_.step(1) }
        GlassButton { look: show_.night; text: show_.space.prefs.seconds + " s"; hint: "Time per Slide"; onClicked: { const all = [2, 3, 5, 8, 12, 20]; show_.space.prefer({ seconds: all[(all.indexOf(show_.space.prefs.seconds) + 1) % all.length] }) } }
        GlassButton { look: show_.night; glyph: "x"; hint: "End Slideshow"; onClicked: show_.end() }
    }
}
