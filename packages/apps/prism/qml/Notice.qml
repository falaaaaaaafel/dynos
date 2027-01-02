import QtQuick
import "../../shell/kit"
import "../../shell/look"

// A few words about what happened. They come out of their middle and go by themselves, and nobody has to answer.
MorphPane {
    id: notice
    property var inner: look              // for the button
    property string title: ""
    property string text: ""
    property string label: ""
    property var act: null
    corner: height / 2
    clear: 0.4
    function put(title, text, label, act) { notice.title = title; notice.text = text; notice.label = label; notice.act = act; open = true; wait.interval = 2600 + 45 * (title.length + text.length) + (label ? 2500 : 0); wait.restart() } // as long as reading takes
    width: Math.min(460, Math.max(words.implicitWidth, 0) + 32 + (label ? button.implicitWidth + 10 : 0), parent ? parent.width - 24 : 460)
    height: words.implicitHeight + 20
    Accessible.role: Accessible.AlertMessage
    Accessible.name: title + " " + text
    Timer { id: wait; running: false; onTriggered: if (over.hovered) restart(); else notice.open = false }
    Column {
        id: words
        anchors { left: parent.left; leftMargin: 16; verticalCenter: parent.verticalCenter }
        width: Math.min(implicitWidth, notice.width - 32 - (notice.label ? button.implicitWidth + 10 : 0))
        Text { width: Math.min(implicitWidth, 430); wrapMode: Text.Wrap; textFormat: Text.PlainText; text: notice.title; color: notice.look.text; font { family: notice.look.font; pixelSize: 13; weight: Font.Medium } }
        Text { visible: text !== ""; width: Math.min(implicitWidth, 430); wrapMode: Text.Wrap; textFormat: Text.PlainText; text: notice.text; color: notice.look.quiet; font { family: notice.look.font; pixelSize: 12 } }
    }
    GlassButton { id: button; visible: notice.label !== ""; anchors { right: parent.right; rightMargin: 8; verticalCenter: parent.verticalCenter } height: 28; look: notice.inner; text: notice.label; onClicked: { notice.open = false; if (notice.act) notice.act() } }
    HoverHandler { id: over }
    TapHandler { enabled: notice.label === ""; onTapped: notice.open = false }
}
