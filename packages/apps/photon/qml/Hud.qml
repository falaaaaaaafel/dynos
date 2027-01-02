import QtQuick
import "../../shell/look"

// A word about what has just happened; it goes away by itself.
Item {
    id: hud
    required property var look
    property string text: ""
    readonly property bool there: opacity > 0
    function say(what) { text = what; opacity = 1; stay.restart() }
    width: Math.min(parent.width - 40, words.implicitWidth + 28)
    height: 32
    opacity: 0
    visible: there
    Behavior on opacity { NumberAnimation { duration: 160 } }
    Timer { id: stay; interval: 1300 + 45 * hud.text.length; onTriggered: hud.opacity = 0 }
    Accessible.role: Accessible.AlertMessage
    Accessible.name: text
    Pane { anchors.fill: parent; look: hud.look; radius: height / 2; clear: 0.4 }
    Text { id: words; anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 28); elide: Text.ElideRight; textFormat: Text.PlainText; text: hud.text; color: hud.look.text; font { family: hud.look.font; pixelSize: 13; weight: Font.Medium } }
}
