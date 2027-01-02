pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Menus.js" as Menus
import "Typing.js" as Typing

// Right of the title, in the order of a Mac: what is going on, the views, the groups, what can be done with what is chosen, and the search.
// In a narrow window they fold together: the views first, then the groups, then what is done with files.
Row {
    id: tools
    required property var look
    required property var space
    readonly property var pane: space.pane
    readonly property real room: space.width
    readonly property bool searching: open
    readonly property bool wide: room > 860            // the search needs no button to open it
    readonly property bool loose: room > (searching && !wide ? 760 : 640)
    spacing: Corner.RIM

    function find() { open = true; field.input.forceActiveFocus(); field.input.selectAll() }
    function show(text) { field.text = text || ""; open = true } // a search that was not typed here
    function leave() { if (open) { open = false; field.text = "" } }
    property bool open: false
    function below(item, items) { const p = item.mapToItem(null, 0, item.height + 6); space.popup(items, p.x, p.y, id => space.run(id)) }

    Item {                                // copies and the like: how far all of them are together
        visible: tools.space.lasting.length > 0
        width: visible ? Corner.CONTROL : 0
        height: Corner.CONTROL
        GlassButton { id: jobs; anchors.fill: parent; look: tools.look; hint: "Activity"; onClicked: { const p = mapToItem(null, width, height + 8); tools.space.showJobs(p.x, p.y) } }
        Ring { anchors.centerIn: parent; width: 18; height: 18; ink: tools.look.text; share: tools.space.jobs.fraction }
    }
    GlassGroup {
        visible: tools.loose
        look: tools.look
        parted: true
        Repeater {
            model: Menus.VIEWS
            GlassButton { required property var modelData; width: 40; look: tools.look; flat: true; glyph: modelData[2]; hint: modelData[1]; on: tools.pane !== null && tools.pane.view === modelData[0]; onClicked: tools.space.run("view:" + modelData[0]) }
        }
    }
    GlassButton { id: view; visible: !tools.loose && tools.room > 430; look: tools.look; opens: true; glyph: (Menus.VIEWS.find(v => tools.pane && v[0] === tools.pane.view) || Menus.VIEWS[0])[2]; hint: "View"; onClicked: tools.below(view, Menus.choice("view", Menus.VIEWS, tools.pane.view)) }
    GlassButton { id: order; visible: tools.room > 520 && (!tools.searching || tools.loose); look: tools.look; glyph: "groups"; opens: true; hint: "Group"; onClicked: tools.below(order, tools.space.orders()) }
    GlassGroup {
        visible: tools.room > 330 || !tools.searching
        look: tools.look
        GlassButton { id: share; visible: tools.loose; look: tools.look; flat: true; glyph: "share"; hint: "Share"; enabled: items.length > 0; readonly property var items: Menus.shares(tools.space.now); onClicked: tools.below(share, items) }
        GlassButton { id: tag; visible: tools.loose; look: tools.look; flat: true; glyph: "tag"; hint: "Tags"; enabled: tools.space.now.picks > 0; onClicked: tools.below(tag, Menus.tags(tools.space.now)) }
        GlassButton { id: more; look: tools.look; flat: true; glyph: "ellipsis"; hint: "Actions"; onClicked: tools.below(more, tools.space.actions()) }
    }
    GlassButton { visible: !tools.wide && !tools.open; look: tools.look; glyph: "search"; hint: "Search"; onClicked: tools.space.run("find") }
    SearchField {
        id: field
        visible: tools.wide || tools.open
        look: tools.look
        width: Math.min(220, tools.room * 0.42)
        input.onActiveFocusChanged: if (input.activeFocus && !tools.open) tools.space.run("find")
        onTextChanged: if (input.activeFocus) tools.space.search({ text: text })
        onCancelled: tools.space.endSearch()
        Component.onCompleted: Typing.listen(input, input.Keys)
        Keys.onPressed: e => { const i = Menus.find(tools.space.menus, Menus.pressed(e)); if (i) { e.accepted = true; tools.space.ordered(i.id) } }
        onSubmitted: { tools.space.pane.forceActiveFocus(); if (!tools.space.pane.list.picks) tools.space.pane.list.pick(0) }
    }
}
