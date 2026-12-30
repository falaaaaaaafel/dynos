pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "Menus.js" as Menus
import "Typing.js" as Typing

// Right of the title: what is going on, the views, the menu of what is chosen, and the search. In a narrow window they
// fold together, the least important first.
Row {
    id: tools
    required property var look
    required property var space
    readonly property var pane: space.pane
    readonly property real room: space.width
    readonly property bool searching: field.visible
    spacing: 8

    function find() { open = true; field.input.forceActiveFocus(); field.input.selectAll() }
    function show(text) { field.text = text || ""; open = true } // a search that was not typed here
    function leave() { if (open) { open = false; field.text = "" } }
    property bool open: false
    function below(item, items) { const p = item.mapToItem(null, 0, item.height + 6); space.popup(items, p.x, p.y, id => space.run(id)) }

    Item {                                // copies and the like: how far all of them are together
        visible: tools.space.lasting.length > 0
        width: visible ? 32 : 0
        height: 32
        GlassButton { id: jobs; anchors.fill: parent; look: tools.look; hint: "Activity"; onClicked: { const p = mapToItem(null, width, height + 8); tools.space.showJobs(p.x, p.y) } }
        Ring { anchors.centerIn: parent; width: 17; height: 17; ink: tools.look.text; share: tools.space.jobs.fraction }
    }
    Item {
        id: views
        visible: tools.room > 620 && !(tools.searching && tools.room < 760)
        width: 4 * 34
        height: 32
        Pane { anchors.fill: parent; look: tools.look; radius: height / 2; shadow: 0; contrast: 4.5 }
        Row {
            Repeater {
                model: [["icons", "layout-grid"], ["list", "list"], ["columns", "columns-3"], ["gallery", "gallery-thumbnails"]]
                GlassButton { required property var modelData; required property int index; width: 34; look: tools.look; flat: true; glyph: modelData[1]; hint: Menus.VIEWS[index][1]; on: tools.pane !== null && tools.pane.view === modelData[0]; onClicked: tools.space.run("view:" + modelData[0]) }
            }
        }
    }
    GlassButton { id: order; visible: tools.room > 460 && !(tools.searching && tools.room < 760); look: tools.look; glyph: "arrow-up-down"; hint: "Sort and Group"; onClicked: tools.below(order, tools.space.orders()) }
    GlassButton { id: more; visible: tools.room > 330 || !tools.searching; look: tools.look; glyph: "ellipsis"; hint: "Actions"; onClicked: tools.below(more, tools.space.actions()) }
    GlassButton { visible: !tools.open; look: tools.look; glyph: "search"; hint: "Search"; onClicked: tools.space.run("find") }
    SearchField {
        id: field
        visible: tools.open
        look: tools.look
        width: Math.min(220, tools.room * 0.42)
        onTextChanged: if (input.activeFocus) tools.space.search({ text: text })
        onCancelled: tools.space.endSearch()
        Component.onCompleted: Typing.listen(input, input.Keys)
        Keys.onPressed: e => { const i = Menus.find(tools.space.menus, Menus.pressed(e)); if (i) { e.accepted = true; tools.space.ordered(i.id) } }
        onSubmitted: { tools.space.pane.forceActiveFocus(); if (!tools.space.pane.list.picks) tools.space.pane.list.pick(0) }
    }
}
