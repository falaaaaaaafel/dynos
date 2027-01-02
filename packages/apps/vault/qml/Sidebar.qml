pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton
import "Menus.js" as Menus

// The places on the left. Files can be let go over them; a folder let go between the favourites becomes one.
Item {
    id: bar
    required property var look
    required property var space
    readonly property var places: space.vault.places
    // What the settings leave out is not here.
    readonly property var shown: { const away = space.prefs.away || []; return away.length ? places.sections.map(s => Object.assign({}, s, { rows: s.rows.filter(r => away.indexOf(r.location) < 0 && away.indexOf(sort(r)) < 0) })).filter(s => s.rows.length) : places.sections }
    function sort(row) { return row.id.startsWith("tag:") ? "tags" : row.id === "trash:" ? "trash" : row.id === space.vault.home ? "home" : row.id === "/" ? "computer" : row.own || row.search || row.id === "recent:" ? "" : row.id.includes("://") || row.id.startsWith("mtp:") || row.id.startsWith("gphoto2:") || row.id.startsWith("afc:") ? "servers" : "disks" }
    property var closed: JSON.parse(space.store.remembered("closed", "[]")) // headings whose rows are folded away
    property int gap: -1                  // where among the favourites something would go
    property int from: -1                 // the favourite that is dragged to another place, and that place
    property int to: -1

    function fold(id) { closed = closed.indexOf(id) >= 0 ? closed.filter(c => c !== id) : closed.concat([id]); space.store.remember("closed", JSON.stringify(closed)) }
    function go(row) { if (row.location) space.run("go:" + row.location); else places.open(row.id) }

    // For the hand: a row, or a gap between two favourites.
    function target(x, y) {
        gap = -1
        for (let s = 0; s < sections.count; ++s) {
            const box = sections.itemAt(s), rows = box ? box.rows : null
            for (let i = 0; rows && i < rows.count; ++i) {
                const r = rows.itemAt(i), p = r.mapFromItem(bar, x, y)
                if (p.x < 0 || p.x > r.width || p.y < 0 || p.y >= r.height) continue
                const own = box.modelData.id === "favourites" && r.modelData.own
                if (own && (p.y < 6 || p.y > r.height - 6)) { gap = i + (p.y > 6 ? 1 : 0); return { path: "favourites:", item: null, at: gap, name: "Favorites" } }
                const l = r.modelData.location
                return l && (l.startsWith("/") || l === "trash:" || l.startsWith("tag:")) ? { path: l, item: r, name: r.modelData.name } : null
            }
        }
        return null
    }

    Flickable {
        id: view
        anchors.fill: parent
        contentHeight: column.height
        clip: true
        Column {
            id: column
            width: view.width
            Repeater {
                id: sections
                model: bar.shown
                Column {
                    id: section
                    required property var modelData
                    required property int index
                    readonly property alias rows: rows
                    readonly property bool shut: bar.closed.indexOf(modelData.id) >= 0
                    width: column.width
                    topPadding: index ? 12 : 0
                    SideRow {
                        visible: section.modelData.title !== ""
                        width: parent.width
                        look: bar.look
                        heading: true
                        text: section.modelData.title
                        Accessible.role: Accessible.Button
                        Accessible.name: text
                        Glyph { visible: over.hovered; name: "chevron-right"; size: 11; line: 2.6; color: bar.look.quiet; rotation: section.shut ? 0 : 90 }
                        Item { parent: section.children[0]; anchors.fill: parent; HoverHandler { id: over } TapHandler { onTapped: bar.fold(section.modelData.id) } }
                    }
                    Repeater {
                        id: rows
                        model: section.shut ? [] : section.modelData.rows
                        SideRow {
                            id: row
                            required property var modelData
                            required property int index
                            readonly property bool aimed: bar.space.hand !== null && bar.space.hand.over !== null && bar.space.hand.over.item === row
                            function receive(momentum) { squash.kick(-momentum) }
                            width: section.width
                            look: bar.look
                            gray: section.modelData.id === "places"
                            glyph: modelData.glyph
                            text: modelData.name
                            tint: modelData.tint || "transparent"
                            chosen: modelData.location !== "" && bar.space.location === modelData.location
                            onClicked: button => {
                                if (button === Qt.LeftButton && clickedWith & (Qt.ControlModifier | Qt.MetaModifier) && modelData.location) return bar.space.apart(modelData.location)
                                if (button === Qt.LeftButton) return bar.go(modelData)
                                const p = mapToItem(null, clickedAt.x, clickedAt.y)
                                bar.space.popup(Menus.place(modelData), p.x, p.y, id => bar.space.onPlace(id, modelData))
                            }
                            Glyph {
                                visible: row.modelData.ejects === true
                                name: "eject"
                                size: 14
                                color: bar.look.quiet
                                Accessible.name: "Eject " + row.text
                                Accessible.role: Accessible.Button
                                TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: bar.places.eject(row.modelData.id) }
                            }
                            Body { id: squash; size: 30; material: Newton.RUBBER; fine: 0.001 }
                            readonly property var form: Newton.squash(squash.value)
                            Body { id: room; size: 30; material: Newton.GLASS; goal: section.modelData.id !== "favourites" || bar.from < 0 ? 0 : row.index > bar.from && row.index <= bar.to ? -row.height : row.index < bar.from && row.index >= bar.to ? row.height : 0 }
                            z: order.active ? 1 : 0
                            transform: [ Scale { origin.x: row.width / 2; origin.y: row.height; xScale: 1 + (row.form.wide - 1) * 0.3; yScale: row.form.tall }, Translate { y: order.active ? order.activeTranslation.y : room.value } ]
                            Rectangle { parent: row; anchors.fill: parent; visible: row.aimed; radius: Corner.free(height); color: "transparent"; border { width: 2; color: bar.look.accent } }
                            Rectangle { parent: row; visible: section.modelData.id === "favourites" && (bar.gap === row.index + 1 || bar.gap === 0 && row.index === 0) && bar.space.hand !== null && bar.space.hand.over !== null && bar.space.hand.over.path === "favourites:"; y: bar.gap ? parent.height - 1 : -1; x: 6; width: parent.width - 12; height: 2; radius: 1; color: bar.look.accent }
                            Item {        // along the list: another order, for which the others make room
                                parent: row
                                anchors.fill: parent
                                DragHandler {
                                    id: order
                                    enabled: row.modelData.own === true
                                    target: null
                                    xAxis.enabled: false
                                    onActiveTranslationChanged: if (active) bar.to = Math.max(0, Math.min(rows.count - 1, Math.round(row.index + activeTranslation.y / row.height)))
                                    onActiveChanged: {
                                        const to = bar.to
                                        bar.to = bar.from = active ? row.index : -1
                                        if (!active && to !== row.index) bar.places.addFavourite(row.modelData.location, to)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
