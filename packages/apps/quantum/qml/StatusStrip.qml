import QtQuick
import org.dynos.quantum
import "../../shell/look"
import "units.js" as Units

// Where one is and what runs there. A number with a unit that is selected shows here what it is in another.
Item {
    id: strip
    required property var look
    property var pane: null
    property bool together: false
    property real inset: 18
    readonly property Session session: pane ? pane.session : null
    readonly property var units: pane ? Units.others(pane.term.selected) : []
    Binding { target: strip.session; property: "watched"; value: true; when: strip.visible && strip.session !== null && Qt.application.state !== Qt.ApplicationSuspended; restoreMode: Binding.RestoreBinding }

    component Word: Text { textFormat: Text.PlainText; anchors.verticalCenter: parent.verticalCenter; color: strip.look.quiet; elide: Text.ElideMiddle; font { family: strip.look.font; pixelSize: 11; features: ({ "tnum": 1 }) } }
    component Sign: Glyph { anchors.verticalCenter: parent.verticalCenter; size: 12; line: 2; color: strip.look.quiet }

    function bytes(b) { return b >= 1e9 ? (b / 1e9).toFixed(1) + " GB" : Math.round(b / 1e6) + " MB" }

    Row {
        id: left
        x: strip.inset
        anchors.verticalCenter: parent.verticalCenter
        height: parent.height
        spacing: 5
        readonly property real most: strip.width - 2 * strip.inset - right.width - 24
        Sign { name: strip.session && strip.session.host ? "server" : "folder" }
        Word {
            width: Math.min(implicitWidth, Math.max(40, left.most - (branch.visible ? branch.width + 30 : 0) - (program.visible ? program.width + 20 : 0)))
            text: strip.session ? (strip.session.host ? strip.session.host + ":" + strip.session.folder : host.shortened(strip.session.folder)) : ""
        }
        Item { width: 8; height: 1; visible: branch.visible }
        Sign { name: "git-branch"; visible: branch.visible }
        Word { id: branch; visible: text !== "" && strip.width > 420; text: strip.session ? strip.session.branch : ""; width: Math.min(implicitWidth, 160) }
        Item { width: 8; height: 1; visible: program.visible }
        Word { id: program; visible: text !== "" && strip.width > 520; text: strip.session ? strip.session.program : ""; color: strip.look.text; width: Math.min(implicitWidth, 160) }
    }
    Row {
        id: right
        anchors { right: parent.right; rightMargin: strip.inset; verticalCenter: parent.verticalCenter }
        height: parent.height
        spacing: 12
        Word { visible: strip.together; text: "Typing into all panes"; color: strip.look.accent }
        Word { visible: strip.units.length > 0; text: strip.units.slice(0, strip.width > 640 ? 3 : 1).map(u => u.text).join("   "); color: strip.look.text }
        Word { visible: strip.session !== null && strip.units.length === 0 && strip.width > 400; text: strip.session ? Math.round(strip.session.load * 100) + " %" : ""; width: 38; horizontalAlignment: Text.AlignRight }
        Word { visible: strip.session !== null && strip.units.length === 0 && strip.width > 400; text: strip.session ? strip.bytes(strip.session.memory) : ""; width: 46; horizontalAlignment: Text.AlignRight }
    }
}
