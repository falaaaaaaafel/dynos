import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// Looks for something in all that the pane has said.
Item {
    id: bar
    required property var room
    required property var look
    property bool open: false
    property bool pattern: false
    property bool exact: false
    readonly property bool there: drop.value > 0.02
    readonly property var term: room.pane ? room.pane.term : null
    readonly property var found: term ? term.found : ({ count: 0, at: 0, wrong: "" })

    width: Math.min(404, room.width - 28)
    height: 44
    visible: there
    opacity: Math.min(1, drop.value * 1.5)
    transform: Translate { y: (drop.value - 1) * 24 }
    Body { id: drop; size: 60; material: bar.open ? Newton.GLASS : Newton.STEEL; fine: 0.005; goal: bar.open ? 1 : 0 }

    function begin() {
        const chosen = term ? term.selected : ""
        if (chosen && !chosen.includes("\n") && chosen.length < 200) field.text = chosen
        open = true
        field.input.forceActiveFocus()
        field.input.selectAll()
        look_()
    }
    function look_() { if (open && term) term.look(field.text, pattern, exact) }
    function end() { open = false; if (term) term.look("", false, false); room.focusPane() }
    function step(way) { if (!open) return begin(); const to = term.step(way); room.pane.glide(to) }

    Pane { anchors.fill: parent; look: bar.look; radius: height / 2 }
    MouseArea { anchors.fill: parent }
    Row {
        anchors { fill: parent; margins: 6 }
        spacing: 2
        SearchField {
            id: field
            width: parent.width - 32 * 4 - 8 - count.width - 8
            look: Look { dark: bar.look.dark; accent: bar.look.accent; solid: true }
            onTextChanged: later.restart()
            onSubmitted: bar.step(-1)
            onCancelled: bar.end()
            input.Keys.onPressed: e => {
                if (e.key === Qt.Key_Return && e.modifiers & Qt.ShiftModifier) { bar.step(1); e.accepted = true }
                else if (e.key === Qt.Key_Up) { bar.step(-1); e.accepted = true }
                else if (e.key === Qt.Key_Down) { bar.step(1); e.accepted = true }
            }
        }
        Timer { id: later; interval: 60; onTriggered: bar.look_() }
        Text {
            id: count
            width: 66
            anchors.verticalCenter: parent.verticalCenter
            horizontalAlignment: Text.AlignHCenter
            elide: Text.ElideRight
            text: field.text === "" ? "" : bar.found.wrong ? "Not a pattern" : bar.found.count === 0 ? "None" : bar.found.at ? bar.found.at + " of " + bar.found.count : bar.found.count
            color: bar.found.wrong ? bar.look.red : bar.look.quiet
            font { family: bar.look.font; pixelSize: bar.found.wrong ? 10 : 11; features: ({ "tnum": 1 }) }
        }
        GlassButton { flat: true; look: bar.look; glyph: "chevron-up"; hint: "Previous"; activeFocusOnTab: false; onClicked: bar.step(-1) }
        GlassButton { flat: true; look: bar.look; glyph: "chevron-down"; hint: "Next"; activeFocusOnTab: false; onClicked: bar.step(1) }
        GlassButton { flat: true; look: bar.look; text: ".*"; implicitWidth: 32; hint: "Pattern"; on: bar.pattern; activeFocusOnTab: false; onClicked: { bar.pattern = !bar.pattern; bar.look_() } }
        GlassButton { flat: true; look: bar.look; text: "Aa"; implicitWidth: 32; hint: "Exact case"; on: bar.exact; activeFocusOnTab: false; onClicked: { bar.exact = !bar.exact; bar.look_() } }
    }
}
