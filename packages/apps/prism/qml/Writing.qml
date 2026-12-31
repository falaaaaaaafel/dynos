pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Typing.js" as Typing

// Words that are being written: in their place on the page, or for a note on a card beside it.
Item {
    id: writing
    required property Item page
    required property var look
    readonly property var e: page.bench.editing
    readonly property bool card: e.kind === "note"
    readonly property real k: page.k
    function end() { page.bench.endTyping(true); page.stage.forceActiveFocus() }
    x: card ? Math.max(8 - page.x + page.stage.glide.x, Math.min(page.stage.glide.x + page.stage.width - 248 - page.x, (e.x + e.width) * k + 8)) : (e.x || 0) * k
    y: card ? Math.max(0, Math.min(page.stage.glide.y + page.stage.height - 170 - page.y, (e.y || 0) * k)) : (e.y || 0) * k
    width: card ? 240 : (e.width || 0) * k
    height: card ? 160 : Math.max(lines.implicitHeight, (e.height || 0) * k)
    rotation: card ? 0 : e.turn || 0

    Rectangle { visible: writing.card; anchors.fill: parent; radius: Corner.free(160); color: writing.look.dark ? "#3b3622" : "#fff8d6"; border { width: 1; color: writing.look.line } }
    Flickable {
        id: view
        anchors { fill: parent; margins: writing.card ? 12 : 0 }
        contentHeight: lines.implicitHeight
        clip: writing.card
        TextEdit {
            id: lines
            width: view.width
            focus: true
            wrapMode: writing.e.grows ? TextEdit.NoWrap : TextEdit.Wrap
            selectByMouse: true
            horizontalAlignment: [TextEdit.AlignLeft, TextEdit.AlignHCenter, TextEdit.AlignRight][writing.card ? 0 : writing.e.align || 0]
            color: writing.card ? writing.look.text : writing.e.colour || "#1d1d1f"
            opacity: writing.card ? 1 : writing.e.opacity === undefined ? 1 : writing.e.opacity
            selectionColor: writing.look.accent
            selectedTextColor: "#ffffff"
            font { family: writing.card ? writing.look.font : writing.e.font || writing.look.font; pixelSize: writing.card ? 13 : Math.max(1, (writing.e.size || 12) * writing.k); bold: !writing.card && writing.e.bold === true; italic: !writing.card && writing.e.italic === true }
            property bool ready: false
            onTextChanged: if (ready) writing.page.bench.type(text)
            Keys.onEscapePressed: writing.end()
            Keys.onPressed: k => { if ((k.key === Qt.Key_Return || k.key === Qt.Key_Enter) && (k.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) { k.accepted = true; writing.end() } }
            Component.onCompleted: { text = writing.e.text || ""; ready = true; forceActiveFocus(); selectAll(); Typing.listen(lines, lines.Keys) }
            onCursorRectangleChanged: if (writing.card && contentHeight > view.height) view.contentY = Math.max(0, Math.min(contentHeight - view.height, cursorRectangle.y - view.height / 2))
        }
    }
    Scroller { visible: writing.card; anchors.fill: view; view: view }
    Text { visible: writing.card && lines.text === ""; x: 12; y: 12; text: "Note"; color: writing.look.quiet; font { family: writing.look.font; pixelSize: 13 } }
}
