pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Something the user has to answer before the window goes on: it comes out of the pointer, and Escape sends it away.
FocusScope {
    id: sheet
    required property var look
    property bool open: false
    property string title: ""
    property string text: ""
    property bool brief: false            // only words: a small card, its buttons as wide as each other
    property real wide: brief ? 280 : 420
    property var buttons: []              // [{ id, label, accent, danger, off }], the last one is the usual
    property alias extra: extra.data      // left of the buttons
    default property alias content: body.data
    readonly property bool there: card.there
    signal pressed(string id)
    signal cancelled()

    anchors.fill: parent
    visible: there
    onOpenChanged: if (open) { hand.bear(card); forceActiveFocus() }
    Press { id: hand; parent: sheet.parent }
    function submit() { const usual = buttons[buttons.length - 1]; if (usual && !usual.off) pressed(usual.id) }
    Keys.onEscapePressed: cancelled()
    Keys.onReturnPressed: submit()
    Keys.onEnterPressed: submit()

    Rectangle { anchors.fill: parent; color: "#000000"; opacity: 0.22 * card.morph.value }
    Shield { anchors.fill: parent; enabled: sheet.open }
    MorphPane {
        id: card
        look: sheet.look
        open: sheet.open
        clear: 0.4                        // there is much to read on it
        x: Math.round((sheet.width - width) / 2)
        y: Math.round((sheet.height - height) / 2)
        width: Math.min(sheet.wide, sheet.width - 24)
        height: Math.min(column.implicitHeight + 2 * Corner.PAD, sheet.height - 24)
        Column {
            id: column
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: Corner.PAD }
            spacing: 14
            Text { width: parent.width; visible: text !== ""; textFormat: Text.PlainText; text: sheet.title; wrapMode: Text.Wrap; color: sheet.look.text; font { family: sheet.look.font; pixelSize: sheet.brief ? 13 : 15; weight: Font.Bold } }
            Text { width: parent.width; visible: text !== ""; textFormat: Text.PlainText; text: sheet.text; wrapMode: Text.Wrap; maximumLineCount: 12; elide: Text.ElideRight; color: sheet.brief ? sheet.look.text : sheet.look.quiet; font { family: sheet.look.font; pixelSize: sheet.brief ? 12 : 13 } }
            Item { id: body; width: parent.width; height: childrenRect.height; visible: height > 0 }
            Item {
                width: parent.width
                height: 32
                Row { id: extra; anchors.verticalCenter: parent.verticalCenter }
                Row {
                    anchors.right: parent.right
                    spacing: 8
                    Repeater {
                        model: sheet.buttons
                        GlassButton { required property var modelData; width: sheet.brief ? (column.width - 8 * (sheet.buttons.length - 1)) / sheet.buttons.length : implicitWidth; look: sheet.look; text: modelData.label; accent: modelData.accent === true; enabled: !modelData.off; onClicked: sheet.pressed(modelData.id) }
                    }
                }
            }
        }
    }
}
