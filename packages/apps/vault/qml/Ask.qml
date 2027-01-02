pragma ComponentBehavior: Bound
import QtQuick

// A question: words, perhaps lines to fill in, perhaps the two files it is about. `ask` is told what to do with the answer.
Sheet {
    id: ask
    property var question: ({})           // { title, text, fields: [{ id, label, value, secret }], files: [{ entry, note }], tick, buttons }
    property var then: null               // (button, { id: text }, ticked) => …; called with "" when it is cancelled
    property bool ticked: false
    property var waiting: []              // questions that come after this one

    brief: !question.fields && !question.files && !question.tick && (question.buttons || []).length < 3
    title: question.title || ""
    text: question.text || ""
    buttons: question.buttons || []
    function put(question, then) {
        if (open) { waiting = waiting.concat([{ question: question, then: then }]); return }
        ask.question = question
        ask.then = then
        ticked = false
        open = true
        if (fields.count) { const f = fields.itemAt(0).input; f.forceActiveFocus(); f.selectAll() }
    }
    function end(button) {
        const values = {}, then = ask.then
        for (let i = 0; i < fields.count; ++i) values[fields.itemAt(i).modelData.id] = fields.itemAt(i).text
        open = false
        ask.then = null
        if (then) then(button, values, ticked)
        const next = waiting[0]
        if (next) { waiting = waiting.slice(1); put(next.question, next.then) }
    }
    onPressed: id => end(id)
    onCancelled: end("")
    extra: Check { visible: !!ask.question.tick; look: ask.look; text: ask.question.tick || ""; on: ask.ticked; onToggled: on => ask.ticked = on }

    Column {
        width: parent.width
        spacing: 8
        Repeater {
            id: fields
            model: ask.question.fields || []
            Field { required property var modelData; width: parent.width; look: ask.look; label: modelData.label || ""; text: modelData.value || ""; secret: modelData.secret === true; onSubmitted: ask.submit() }
        }
        Repeater {
            model: ask.question.files || []
            Item {
                id: file
                required property var modelData
                width: parent.width
                height: 52
                FileIcon { id: picture; width: 44; height: 44; size: 44; entry: file.modelData.entry; look: ask.look }
                Column {
                    anchors { left: picture.right; leftMargin: 12; right: parent.right; verticalCenter: picture.verticalCenter }
                    spacing: 2
                    Text { textFormat: Text.PlainText; text: file.modelData.note; color: ask.look.text; font { family: ask.look.font; pixelSize: 13; weight: Font.Medium } }
                    Text { width: parent.width; elide: Text.ElideRight; textFormat: Text.PlainText; text: file.modelData.entry.dateText + (file.modelData.entry.folder ? "" : ", " + file.modelData.entry.sizeText); color: ask.look.quiet; font { family: ask.look.font; pixelSize: 12 } }
                }
            }
        }
    }
}
