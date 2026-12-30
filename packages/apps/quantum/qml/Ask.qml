import QtQuick
import "../../shell/kit"

// One question. put({ title, text: to look at, field: to change, yes: "Paste", danger, then: value => … })
Sheet {
    id: ask
    property var it: ({ title: "", yes: "" })
    dim: 0.12
    wide: it.text ? 460 : 340
    tall: column.implicitHeight + 2 * edge
    away: (room.height - tall) / 2

    function put(what) {
        it = what
        open = true
        if (what.field === undefined) return yes.forceActiveFocus()
        field.text = what.field
        field.input.forceActiveFocus()
        field.input.selectAll()
    }
    function answer() { const it = ask.it; shut(); it.then(field.text) }
    onCancelled: shut()
    Keys.onEscapePressed: shut()
    Keys.onReturnPressed: answer()

    Column {
        id: column
        width: parent.width
        spacing: 12
        Text { width: parent.width; text: ask.it.title; textFormat: Text.PlainText; wrapMode: Text.Wrap; maximumLineCount: 4; elide: Text.ElideRight; color: ask.look.text; font { family: ask.look.font; pixelSize: 14; weight: Font.DemiBold } }
        Text {
            visible: !!ask.it.text
            width: parent.width
            text: (ask.it.text || "").slice(0, 2000)
            textFormat: Text.PlainText
            wrapMode: Text.WrapAnywhere
            maximumLineCount: 8
            elide: Text.ElideRight
            color: ask.look.quiet
            font { family: ask.room.settings.family || host.font; pixelSize: 12 }
        }
        SearchField { id: field; visible: ask.it.field !== undefined; width: parent.width; look: ask.inner; glyph: ""; hint: ""; onSubmitted: ask.answer(); onCancelled: ask.shut() }
        Row {
            anchors.right: parent.right
            spacing: 8
            GlassButton { look: ask.inner; text: "Cancel"; onClicked: ask.shut() }
            GlassButton { id: yes; look: ask.inner; accent: true; text: ask.it.yes; onClicked: ask.answer() }
        }
    }
}
