pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// All commands of the window, and those that ran in it, found by a few of their letters.
Sheet {
    id: palette
    wide: 540
    tall: 36 + 2 * edge + Math.min(10, Math.max(1, list.count)) * 30
    away: Math.min(room.barHeight + 12, (room.height - tall) / 2)
    property var all: []

    function begin() {
        const past = [], seen = {}
        for (const t of Array.from(room.tabs)) for (const id in t.panes) for (const c of t.panes[id].session.commands()) if (!seen[c.text]) { seen[c.text] = true; past.push(c) }
        past.sort((a, b) => b.began - a.began)
        all = past.slice(0, 500).map(c => ({ label: c.text.replace(/\s*\n\s*/g, " ↩ "), way: "", mono: true, text: c.text, bad: c.done && c.exit > 0 }))
            .concat(room.actions.filter(a => !a.off && !a.id.startsWith("palette") && (a.id !== "tab" || a.key)).map(a => ({ label: a.label.replace("…", ""), way: a.way, key: a.key, id: a.id, value: a.value })))
        field.text = ""
        open = true
        field.input.forceActiveFocus()
        sift()
    }
    // The letters have to come in this order. The nearer they stand together, and the earlier, the better.
    function fit(what, label) {
        let at = -1, cost = 0
        for (const c of what) {
            const next = label.indexOf(c, at + 1)
            if (next < 0) return -1
            cost += at < 0 ? next * 0.5 : (next - at - 1) * 2
            at = next
        }
        return cost + label.length * 0.05
    }
    function sift() {
        const what = field.text.toLowerCase().replace(/\s+/g, "")
        list.model = what === "" ? all.filter((e, i) => !e.mono || i < 5)
            : all.map(e => ({ e: e, cost: fit(what, (e.label + " " + e.way).toLowerCase()) })).filter(f => f.cost >= 0).sort((a, b) => a.cost - b.cost).slice(0, 60).map(f => f.e)
        list.currentIndex = 0
    }
    function choose(e) {
        shut()
        if (!e) return
        e.mono ? room.pane.session.paste(e.text) : room.run(e.id, e.value) // a command is only written: Return is up to the user
    }
    onCancelled: shut()

    SearchField {
        id: field
        width: parent.width
        look: palette.inner
        hint: "Command"
        onTextChanged: palette.sift()
        onSubmitted: palette.choose(list.model[list.currentIndex])
        onCancelled: palette.shut()
        input.Keys.onPressed: e => {
            if (e.key === Qt.Key_Down) list.incrementCurrentIndex()
            else if (e.key === Qt.Key_Up) list.decrementCurrentIndex()
            else return
            e.accepted = true
        }
    }
    Scroller { anchors.fill: list; view: list }
    ListView {
        id: list
        anchors { fill: parent; topMargin: 40; bottomMargin: -8 }
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        highlightMoveDuration: 0
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            width: list.width
            height: 30
            readonly property bool lit: ListView.isCurrentItem
            Rectangle { anchors.fill: parent; radius: Corner.free(height); color: palette.look.accent; visible: row.lit }
            Text {
                anchors { left: parent.left; leftMargin: 10; right: end.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
                text: row.modelData.label
                textFormat: Text.PlainText
                elide: Text.ElideRight
                color: row.lit ? "#ffffff" : row.modelData.bad ? palette.look.quiet : palette.look.text
                font { family: row.modelData.mono ? palette.room.settings.family || host.font : palette.look.font; pixelSize: row.modelData.mono ? 12 : 13 }
            }
            Text {
                id: end
                anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter }
                textFormat: Text.PlainText
                text: row.modelData.key || row.modelData.way
                color: row.lit ? "#ffffff" : palette.look.quiet
                font { family: palette.look.font; pixelSize: 12 }
            }
            HoverHandler { onPointChanged: if (hovered) list.currentIndex = row.index }
            TapHandler { onTapped: palette.choose(row.modelData) }
        }
    }
    Text { visible: list.count === 0; anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 47 } text: "None"; color: palette.look.quiet; font { family: palette.look.font; pixelSize: 13 } }
}
