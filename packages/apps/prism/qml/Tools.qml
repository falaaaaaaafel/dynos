pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Menus.js" as Menus
import "Typing.js" as Typing

// Right of the title: how large it is seen, turning, the tools to mark it up, what else there is, and the search. In a narrow window
// they fold together, the least important first.
Row {
    id: tools
    required property var look
    required property var space
    readonly property var stage: space.stage
    readonly property real room: space.width
    property bool open: false
    readonly property bool tight: open && room < 860
    spacing: Corner.RIM

    function find(text) { open = true; field.input.forceActiveFocus(); if (text) { field.text = text; space.search(text) } else field.input.selectAll() }
    function leave() { if (open) { open = false; field.text = "" } }
    function below(item, items) { const p = item.mapToItem(null, 0, item.height + 6); space.popup(items, p.x, p.y, id => space.run(id)) }

    readonly property bool has: stage !== null
    GlassGroup {                          // how large it is seen
        visible: tools.has && tools.room > 560 && !tools.tight
        look: tools.look
        parted: true
        GlassButton { look: tools.look; flat: true; glyph: "zoom-out"; hint: "Zoom Out"; onClicked: tools.space.run("smaller") }
        GlassButton { look: tools.look; flat: true; glyph: "zoom-one"; hint: "Actual Size" + (tools.stage ? " (now " + tools.stage.percent + "%)" : ""); onClicked: tools.space.run("actual") }
        GlassButton { look: tools.look; flat: true; glyph: "zoom-in"; hint: "Zoom In"; onClicked: tools.space.run("bigger") }
    }
    GlassGroup {                          // a pen for the words, and which one
        visible: tools.has && tools.space.pdf && tools.room > 820 && !tools.tight
        look: tools.look
        parted: true
        GlassButton { look: tools.look; flat: true; glyph: "highlighter"; hint: "Highlight"; enabled: tools.space.now.notes_; on: ["highlight", "underline", "strike"].indexOf(tools.space.now.tool) >= 0; onClicked: tools.space.run("tool:" + (on ? "" : "highlight")) }
        GlassButton { id: strokes; width: 28; look: tools.look; flat: true; hint: "Highlight, Underline or Strikethrough"; enabled: tools.space.now.notes_; onClicked: tools.below(strokes, Menus.strokes(tools.space.now)); Glyph { anchors.centerIn: parent; name: "chevron-down"; size: 11; line: 2.8; color: tools.look.text } }
    }
    GlassGroup {                          // what is changed at once
        visible: tools.has && tools.room > 640 && !tools.tight
        look: tools.look
        GlassButton { visible: tools.space.now.picture && tools.room > 900; look: tools.look; flat: true; glyph: "wand-sparkles"; hint: "Remove Background"; enabled: tools.space.now.change; onClicked: tools.space.run("ground") }
        GlassButton { look: tools.look; flat: true; glyph: "turn-left"; hint: "Rotate Left"; enabled: tools.space.now.change; onClicked: m => tools.space.run(m & Qt.AltModifier ? "rotate:1" : "rotate:-1") }
    }
    GlassButton { visible: tools.has && (tools.room > 420 || !tools.open); look: tools.look; glyph: "markup"; hint: "Markup Toolbar"; on: tools.space.marking; onClicked: tools.space.run("mark-bar") }
    GlassGroup {
        visible: tools.room > 330 || !tools.open
        look: tools.look
        GlassButton { visible: tools.has && tools.room > 700 && !tools.tight; look: tools.look; flat: true; glyph: "info"; hint: "Inspector"; on: tools.space.panel === "info"; onClicked: tools.space.run("info") }
        GlassButton { id: more; look: tools.look; flat: true; glyph: "ellipsis"; hint: "Actions"; onClicked: tools.below(more, Menus.more(tools.space.now)) }
    }
    GlassButton { visible: !tools.open && tools.has; look: tools.look; glyph: "search"; hint: "Search"; onClicked: tools.space.run("find") }
    SearchField {
        id: field
        visible: tools.open
        look: tools.look
        width: Math.min(200, tools.room * 0.42)
        onTextChanged: if (input.activeFocus) wait.restart()
        onCancelled: tools.space.endSearch()
        onSubmitted: { if (wait.running) { wait.stop(); tools.space.search(text) } else tools.space.found(1) }
        Component.onCompleted: Typing.listen(input, input.Keys)
        Keys.onPressed: e => { const i = Menus.find(tools.space.menus, Menus.pressed(e)); if (i && !i.off) { e.accepted = true; tools.space.ordered(i.id) } }
        Timer { id: wait; interval: 180; onTriggered: tools.space.search(field.text) }
    }
    GlassGroup {                          // to the next that was found, and back
        visible: tools.open && tools.space.now.hits > 0 && tools.room > 520
        look: tools.look
        parted: true
        GlassButton { look: tools.look; flat: true; glyph: "chevron-up"; hint: "Find Previous"; onClicked: tools.space.run("find-last") }
        GlassButton { look: tools.look; flat: true; glyph: "chevron-down"; hint: "Find Next"; onClicked: tools.space.run("find-next") }
    }
}
