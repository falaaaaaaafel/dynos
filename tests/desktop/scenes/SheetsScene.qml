import QtQuick
import "../shell/kit"
import "../shell/look"
import "../apps/prism" as Prism
import "../apps/quantum" as Quantum
import "../apps/vault" as Vault

// What the apps ask and tell: a question, the line that finds something in a terminal, a few words
// about what happened. They come at 0.1 s and go at 1.1 s.
Item {
    id: all
    implicitWidth: 1500
    implicitHeight: 480
    property int step: 0
    function at(t) { if (step === 0 && t > 0.1) { step = 1; begin() } else if (step === 1 && t > 1.1) { step = 2; end() } }
    function begin() { question.open = true; find.open = true; notice.put("Saved to Downloads", "one.png", "Show", null); command.open = true }
    function end() { question.open = false; find.open = false; notice.open = false; command.open = false }

    Look { id: theme; dark: true; solid: true }
    component Win: Rectangle {
        width: 490
        height: 460
        y: 10
        radius: 16
        color: "#20242c"
        Column { x: 24; y: 40; spacing: 12; Repeater { model: 15; Rectangle { required property int index; width: 200 + (index * 71) % 220; height: 14; radius: 7; color: Qt.hsla(index / 15, 0.5, 0.5, 1) } } }
    }
    Win {
        x: 5
        Vault.Sheet { id: question; look: theme; title: "Rename 3 items?"; text: "They keep their endings."; buttons: [{ id: "no", label: "Cancel" }, { id: "yes", label: "Rename", accent: true }] }
    }
    Win {
        id: room
        x: 505
        property var pane: null
        function focusPane() { }
        Quantum.FindBar { id: find; room: room; look: theme; anchors { right: parent.right; rightMargin: 14; top: parent.top; topMargin: 12 } }
        Quantum.Sheet { id: command; room: room; look: theme; Text { text: "Close this tab?"; color: theme.text; font { family: theme.font; pixelSize: 15 } } }
    }
    Win {
        x: 1005
        Prism.Notice { id: notice; look: theme; anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: 16 } }
    }
}
