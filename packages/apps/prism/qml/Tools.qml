pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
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
    spacing: 8

    function find(text) { open = true; field.input.forceActiveFocus(); if (text) { field.text = text; space.search(text) } else field.input.selectAll() }
    function leave() { if (open) { open = false; field.text = "" } }
    function below(item, items) { const p = item.mapToItem(null, 0, item.height + 6); space.popup(items, p.x, p.y, id => space.run(id)) }

    Item {                                // smaller, how large, larger
        visible: tools.stage !== null && tools.room > 560 && !tools.tight
        width: visible ? 34 + 56 + 34 : 0
        height: 32
        Pane { anchors.fill: parent; look: tools.look; radius: height / 2; shadow: 0; contrast: 4.5 }
        Row {
            GlassButton { width: 34; look: tools.look; flat: true; glyph: "minus"; hint: "Zoom Out"; onClicked: tools.space.run("smaller") }
            GlassButton { id: size; width: 56; look: tools.look; flat: true; hint: "Zoom"; Text { anchors.centerIn: parent; text: tools.stage ? tools.stage.percent + "%" : ""; color: tools.look.text; font { family: tools.look.font; pixelSize: 12; features: ({ tnum: 1 }) } } onClicked: tools.below(size, Menus.views(tools.space.now)) }
            GlassButton { width: 34; look: tools.look; flat: true; glyph: "plus"; hint: "Zoom In"; onClicked: tools.space.run("bigger") }
        }
    }
    GlassButton { visible: tools.stage !== null && tools.room > 640 && !tools.tight; enabled: tools.space.now.change; look: tools.look; glyph: "rotate-cw"; hint: "Rotate Right"; onClicked: tools.space.run("rotate:1") }
    ToolButton { visible: tools.stage !== null && (tools.room > 420 || !tools.open); look: tools.look; mark: "pencil"; hint: "Markup Toolbar"; on: tools.space.marking; onClicked: tools.space.run("mark-bar") }
    GlassButton { visible: tools.stage !== null && tools.room > 700 && !tools.tight; look: tools.look; glyph: "info"; hint: "Inspector"; on: tools.space.panel === "info"; onClicked: tools.space.run("info") }
    GlassButton { id: more; visible: tools.room > 330 || !tools.open; look: tools.look; glyph: "ellipsis"; hint: "Actions"; onClicked: tools.below(more, Menus.more(tools.space.now)) }
    GlassButton { visible: !tools.open && tools.stage !== null; look: tools.look; glyph: "search"; hint: "Search"; onClicked: tools.space.run("find") }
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
    Item {                                // which of how many, and to the next
        visible: tools.open && tools.space.now.hits > 0 && tools.room > 520
        width: visible ? 68 : 0
        height: 32
        Pane { anchors.fill: parent; look: tools.look; radius: height / 2; shadow: 0; contrast: 4.5 }
        GlassButton { width: 34; look: tools.look; flat: true; glyph: "chevron-up"; hint: "Find Previous"; onClicked: tools.space.run("find-last") }
        GlassButton { x: 34; width: 34; look: tools.look; flat: true; glyph: "chevron-down"; hint: "Find Next"; onClicked: tools.space.run("find-next") }
    }
}
