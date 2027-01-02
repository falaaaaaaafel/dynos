pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner

// While searching: where, for what, and which of those. Each word opens its choices.
Item {
    id: bar
    required property var look
    required property var space
    property var query: ({})
    implicitHeight: 26 + 2 * Corner.PLATE
    readonly property var days: [["", "Any Date"], ["0", "Today"], ["7", "Last 7 Days"], ["30", "Last 30 Days"], ["365", "Last Year"]]
    readonly property var sizes: [["", "Any Size"], ["0:999999", "Under 1 MB"], ["1000000:99999999", "1 to 100 MB"], ["100000000:999999999", "100 MB to 1 GB"], ["1000000000:-1", "Over 1 GB"]]
    readonly property string home: space.vault.home
    readonly property string here: space.searchedFrom

    function start(d) { if (d === "") return 0; const t = new Date(); t.setHours(0, 0, 0, 0); return Math.floor(t.getTime() / 1000) - Number(d) * 86400 }
    readonly property string day: { if (!query.after) return ""; const d = days.find(d => d[0] !== "" && Math.abs(start(d[0]) - query.after) < 7200); return d ? d[0] : "" }
    readonly property string bytes: query.least >= 0 || query.most >= 0 ? (query.least || 0) + ":" + (query.most === undefined ? -1 : query.most) : ""

    component Choice: GlassButton {
        id: choice
        property var list: []             // [[id, label]]
        property string chosen: ""
        signal taken(string id)
        look: bar.look
        flat: true
        height: 26
        text: { const c = list.find(l => l[0] === chosen); return c ? c[1] : "" }
        onClicked: { const p = mapToItem(null, 0, height + 4); bar.space.popup(list.map(l => ({ id: "=" + l[0], label: l[1], checked: l[0] === chosen })), p.x, p.y, id => taken(id.slice(1))) }
    }
    Rectangle { anchors.fill: parent; color: bar.look.dark ? "#1e1e20" : "#ffffff" }
    Scroller { anchors.fill: strip; view: strip; sideways: true }
    Flickable {
        id: strip
        anchors { fill: parent; leftMargin: Corner.PLATE; rightMargin: save.width + Corner.PLATE + 8 }
        contentWidth: row.width
        clip: true
        Row {
            id: row
            anchors.verticalCenter: parent.verticalCenter
            spacing: 2
            Text { height: 26; verticalAlignment: Text.AlignVCenter; rightPadding: 6; leftPadding: Corner.PAD - Corner.PLATE; text: "Search:"; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12 } }
            Choice { list: (bar.here && bar.here !== bar.home ? [[bar.here, "“" + bar.here.slice(bar.here.lastIndexOf("/") + 1) + "”"]] : []).concat([[bar.home, "Home"]]); chosen: bar.query.root || ""; onTaken: id => bar.space.search({ root: id }) }
            Choice { list: [["", "Name"], ["1", "Contents"]]; chosen: bar.query.inside ? "1" : ""; onTaken: id => bar.space.search({ inside: id === "1" }) }
            Choice { list: [["", "Any Kind"]].concat(bar.space.vault.groups().map(g => [g.id, g.name])); chosen: bar.query.group || ""; onTaken: id => bar.space.search({ group: id }) }
            Choice { list: bar.days; chosen: bar.day; onTaken: id => bar.space.search({ after: bar.start(id) }) }
            Choice { list: bar.sizes; chosen: bar.bytes; onTaken: id => { const s = id.split(":"); bar.space.search({ least: id ? Number(s[0]) : -1, most: id ? Number(s[1]) : -1 }) } }
            Choice { list: [["", "Any Tag"]].concat(bar.space.vault.colours().map(c => [c.name, c.name])); chosen: bar.query.tag || ""; onTaken: id => bar.space.search({ tag: id }) }
        }
    }
    GlassButton { id: save; anchors { right: parent.right; rightMargin: Corner.PLATE; verticalCenter: parent.verticalCenter } height: 26; look: bar.look; text: "Save"; onClicked: bar.space.run("save-search") }
    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom } height: 1; color: bar.look.line }
}
