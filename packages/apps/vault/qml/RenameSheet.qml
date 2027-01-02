pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Many names at once, and what comes of it, before anything is done.
Sheet {
    id: sheet
    required property var vault
    property var files: []
    property string mode: "replace"
    readonly property var how: mode === "replace" ? { mode: mode, find: find.text, "with": put.text, exact: exact.on }
        : mode === "add" ? { mode: mode, text: text.text, before: where.chosen === "before" }
        : { mode: mode, base: base.text, start: Number(start.text) || 0, digits: Number(digits.text) || 1, before: where.chosen === "before" }
    readonly property var names: open && files.length ? vault.renamed(files, how) : []
    readonly property var wrong: names.find(n => n.wrong) || null
    signal started(var files, var names)

    function ask(paths) { files = paths; base.text = ""; find.text = ""; put.text = ""; text.text = ""; open = true; (mode === "replace" ? find : mode === "add" ? text : base).input.forceActiveFocus() }
    wide: 520
    title: "Rename " + files.length + " Items"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Rename", accent: true, off: wrong !== null || names.every(n => n.from === n.to) }]
    onCancelled: open = false
    onPressed: id => { const to = names.map(n => n.to), from = files; open = false; if (id) started(from, to) }

    Column {
        width: parent.width
        spacing: 10
        Segments { width: parent.width; look: sheet.look; chosen: sheet.mode; onPicked: id => sheet.mode = id; items: [{ id: "replace", label: "Replace Text" }, { id: "add", label: "Add Text" }, { id: "count", label: "Number" }, { id: "date", label: "Date" }] }
        Field { id: find; visible: sheet.mode === "replace"; width: parent.width; look: sheet.look; label: "Find"; onSubmitted: sheet.submit() }
        Field { id: put; visible: sheet.mode === "replace"; width: parent.width; look: sheet.look; label: "Replace with"; onSubmitted: sheet.submit() }
        Check { id: exact; visible: sheet.mode === "replace"; x: 90; look: sheet.look; text: "Match case"; onToggled: on => exact.on = on }
        Field { id: text; visible: sheet.mode === "add"; width: parent.width; look: sheet.look; label: "Text"; onSubmitted: sheet.submit() }
        Field { id: base; visible: sheet.mode === "count" || sheet.mode === "date"; width: parent.width; look: sheet.look; label: "Name"; onSubmitted: sheet.submit() }
        Row {
            visible: sheet.mode === "count"
            spacing: 8
            Field { id: start; width: 170; look: sheet.look; label: "Start at"; text: "1"; input.validator: IntValidator { bottom: 0; top: 999999 } }
            Field { id: digits; width: 130; lead: 62; look: sheet.look; label: "Digits"; text: "2"; input.validator: IntValidator { bottom: 1; top: 9 } }
        }
        Segments { id: where; visible: sheet.mode !== "replace"; x: 90; width: 220; look: sheet.look; chosen: "after"; items: [{ id: "before", label: "Before" }, { id: "after", label: "After" }]; onPicked: id => where.chosen = id }
        Rectangle {
            width: parent.width
            height: Math.max(48, Math.min(190, sheet.height - 380, sheet.names.length * 22 + 12))
            radius: Corner.free(height)
            color: sheet.look.card
            border { width: 1; color: sheet.look.line }
            ListView {
                id: list
                anchors { fill: parent; margins: 6 }
                clip: true
                model: sheet.names
                delegate: Item {
                    id: line
                    required property var modelData
                    width: list.width
                    height: 22
                    Text { id: old; x: 6; width: parent.width / 2 - 20; anchors.verticalCenter: parent.verticalCenter; elide: Text.ElideMiddle; textFormat: Text.PlainText; text: line.modelData.from; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
                    Glyph { anchors { left: old.right; verticalCenter: parent.verticalCenter } name: "chevron-right"; size: 12; color: sheet.look.quiet }
                    Text { anchors { left: old.right; leftMargin: 20; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } elide: Text.ElideMiddle; textFormat: Text.PlainText; text: line.modelData.to; color: line.modelData.wrong ? sheet.look.red : line.modelData.to === line.modelData.from ? sheet.look.quiet : sheet.look.text; font: old.font }
                }
            }
            Scroller { anchors.fill: list; view: list }
        }
        Text { width: parent.width; visible: sheet.wrong !== null; textFormat: Text.PlainText; text: sheet.wrong ? sheet.wrong.wrong : ""; wrapMode: Text.Wrap; color: sheet.look.red; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
