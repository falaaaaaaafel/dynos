import QtQuick
import "../look"
import "../look/Corner.js" as Corner

// A box to tick, with its words. Vault draws its own the same way (packages/apps/vault/qml/Check.qml).
Item {
    id: check
    required property var look
    property string text: ""
    property bool on: false
    signal toggled(bool on)

    implicitHeight: Math.max(22, words.implicitHeight + 6)
    implicitWidth: words.implicitWidth + 24
    activeFocusOnTab: true
    opacity: enabled ? 1 : 0.4
    Accessible.role: Accessible.CheckBox
    Accessible.name: text
    Accessible.checked: on
    Keys.onSpacePressed: toggled(!on)
    Rectangle {
        width: 16
        height: 16
        anchors.verticalCenter: parent.verticalCenter
        radius: Corner.free(height)
        color: check.on ? check.look.accent : check.look.card
        border { width: check.activeFocus ? 2 : 1; color: check.activeFocus || check.on ? check.look.accent : check.look.quiet }
        Glyph { visible: check.on; anchors.centerIn: parent; name: "check"; size: 12; line: 3.2; color: "#ffffff" }
    }
    Text { id: words; x: 24; anchors.verticalCenter: parent.verticalCenter; width: check.width - x; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: check.text; color: check.look.text; font { family: check.look.font; pixelSize: 13 } }
    TapHandler { onTapped: check.toggled(!check.on) }
}
