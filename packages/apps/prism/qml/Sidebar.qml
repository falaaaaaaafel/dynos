pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "Held.js" as Held
import "Menus.js" as Menus
import "PageList.js" as PageList

// Left: the pages, what they are about, what was written on them, where one was, and what was found.
Item {
    id: bar
    required property var look
    required property var space
    readonly property var doc: space.doc
    readonly property var folio: space.folio
    readonly property string side: folio && !space.pdf && (space.side === "contents" || space.side === "marks") ? "pages" : space.side
    readonly property var kinds: Menus.SIDES.filter(s => space.pdf ? s[0] !== "found" || space.searching : s[0] === "pages" || s[0] === "notes" || s[0] === "found" && space.searching)

    component Quiet: Text { width: parent ? parent.width - 16 : 0; x: 8; topPadding: 10; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12 } }

    Row {
        id: heads
        visible: bar.folio !== null
        anchors.horizontalCenter: parent.horizontalCenter
        height: 32
        Repeater { model: bar.kinds; GlassButton { required property var modelData; width: 36; height: 30; look: bar.look; flat: true; glyph: modelData[3]; hint: modelData[1]; on: bar.side === modelData[0]; onClicked: { if (modelData[0] !== bar.side) bar.space.run("side:" + modelData[0]) } } }
    }
    Carry { id: carry; space: bar.space }

    // ---- pages ----------------------------------------------------------------------------------------------------------------------
    Loader {
        anchors { fill: parent; topMargin: 36 }
        active: bar.folio !== null && bar.side === "pages"
        sourceComponent: Item {
            ListView {
                id: pages
                anchors.fill: parent
                model: bar.folio
                clip: true
                cacheBuffer: 300
                focus: true
                activeFocusOnTab: true
                keyNavigationEnabled: false
                readonly property real room: Math.min(150, width - 40)
                delegate: Leaflet {
                    width: pages.width
                    height: implicitHeight
                    tight: true
                    room: pages.room
                    look: bar.look
                    doc: bar.doc
                    picked: bar.doc !== null && bar.doc.picks.indexOf(leaf) >= 0
                    onPressed: m => { pages.forceActiveFocus(); const p = PageList.chosen(bar.doc, index, m); if (!p.length) bar.space.jump(index); bar.space.pick(p) }
                    onOpened: bar.space.rest()
                    onMenued: (x, y) => { if (bar.doc.picks.indexOf(leaf) < 0) { bar.space.pick([]); bar.space.jump(index) } bar.space.popup(Menus.page(Object.assign({}, bar.space.now, { picks: bar.doc.picks.length })), x, y, id => bar.space.run(id)) }
                    onLifted: carry.lift(bar.doc, PageList.carried(bar.doc, index), paper)
                }
                Keys.onPressed: e => {
                    const by = { [Qt.Key_Up]: -1, [Qt.Key_Down]: 1, [Qt.Key_PageUp]: -5, [Qt.Key_PageDown]: 5 }[e.key], f = bar.folio
                    if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier | Qt.AltModifier)) return
                    if (by) { e.accepted = true; const to = Math.max(0, Math.min(f.count - 1, f.current + by)); if (e.modifiers & Qt.ShiftModifier) { const has = bar.doc.picks.length ? bar.doc.picks : [f.currentLeaf], l = f.leafAt(to); bar.space.pick(has.indexOf(l) >= 0 ? has.filter(x => x !== f.currentLeaf) : has.concat([l])) } else bar.space.pick([]); bar.space.stage.goTo(to) }
                    else if (e.key === Qt.Key_Home || e.key === Qt.Key_End) { e.accepted = true; bar.space.stage.goTo(e.key === Qt.Key_Home ? 0 : f.count - 1) }
                    else if ((e.key === Qt.Key_Backspace || e.key === Qt.Key_Delete) && bar.space.now.change && (bar.doc.picks.length || 1) < f.count) { e.accepted = true; bar.space.run("page-delete") }
                    else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { e.accepted = true; bar.space.rest() }
                    else if (e.key === Qt.Key_Escape && bar.doc.picks.length) { e.accepted = true; bar.space.pick([]) }
                }
                function follow() { const i = itemAtIndex(bar.folio.current); if (!i) return positionViewAtIndex(bar.folio.current, ListView.Center); if (i.y < contentY || i.y + i.height > contentY + height) roll.glideTo(i.y - originY - (height - i.height) / 2) }
                Component.onCompleted: Qt.callLater(() => { if (bar.folio) positionViewAtIndex(bar.folio.current, ListView.Center) })
                Connections { target: bar.folio; function onCurrentChanged() { pages.follow() } }
            }
            Scroller { id: roll; anchors.fill: pages; view: pages }
            DropArea {                    // between two pages
                id: land
                anchors.fill: parent
                keys: [Held.KIND, "text/uri-list"]
                readonly property real y_: drag.y + pages.contentY
                readonly property Item below: { let i = pages.itemAt(pages.width / 2, y_); return i && y_ > i.y + i.height / 2 ? pages.itemAtIndex(i.index + 1) : i } // qmllint disable
                readonly property int at: below ? below.index : bar.folio && y_ > 40 ? bar.folio.count : 0 // qmllint disable
                readonly property real line: below ? below.y : pages.count ? pages.originY + pages.contentHeight : 0
                onDropped: d => PageList.dropped(bar.doc, d, at, bar.space.now.change)
                Timer { interval: 16; repeat: true; running: land.containsDrag && (land.drag.y < 40 || land.drag.y > land.height - 40); onTriggered: pages.contentY = Math.max(pages.originY, Math.min(pages.originY + Math.max(0, pages.contentHeight - pages.height), pages.contentY + (land.drag.y < 40 ? -8 : 8))) }
                Rectangle { visible: land.containsDrag; x: 10; width: parent.width - 20; height: 3; radius: 1.5; y: land.line - pages.contentY - 1; color: bar.look.accent }
            }
        }
    }

    // ---- contents ---------------------------------------------------------------------------------------------------------------------
    Loader {
        anchors { fill: parent; topMargin: 36 }
        active: bar.folio !== null && bar.side === "contents"
        sourceComponent: Item {
            id: contents
            property var folds: ({})      // by their place: whether it is open, if that is not what the document says
            readonly property var all: bar.folio ? bar.folio.outline : []
            readonly property var rows: {  // the ones that can be seen
                const out = []
                let hidden = 99
                all.forEach((h, i) => {
                    if (h.depth > hidden) return
                    hidden = 99
                    const more = i + 1 < all.length && all[i + 1].depth > h.depth, open = folds[i] === undefined ? h.open || h.depth === 0 && all.length < 40 : folds[i]
                    if (more && !open) hidden = h.depth
                    out.push({ at: i, title: h.title, depth: h.depth, index: h.index, y: h.y, label: h.label, more: more, open: open })
                })
                return out
            }
            readonly property int now: { let best = -1; for (let i = 0; i < all.length; ++i) if (all[i].index >= 0 && all[i].index <= (bar.folio ? bar.folio.current : 0)) best = i; return best }
            Quiet { visible: contents.all.length === 0; text: "This document has no table of contents." }
            ListView {
                id: heads_
                anchors.fill: parent
                clip: true
                model: contents.rows
                delegate: SideRow {
                    id: row
                    required property var modelData
                    width: heads_.width
                    look: bar.look
                    text: modelData.title
                    depth: modelData.depth - 1
                    count: modelData.label
                    chosen: contents.now === modelData.at
                    activeFocusOnTab: true
                    Accessible.role: Accessible.TreeItem
                    Accessible.name: text
                    function go() { if (modelData.index >= 0) { bar.space.leaveMark(); bar.space.setTable(false); bar.space.stage.goTo(modelData.index, modelData.y > 0 ? modelData.y : undefined) } }
                    onClicked: go()
                    Keys.onReturnPressed: go()
                    Keys.onSpacePressed: go()
                    Keys.onRightPressed: contents.folds = Object.assign({}, contents.folds, { [modelData.at]: true })
                    Keys.onLeftPressed: contents.folds = Object.assign({}, contents.folds, { [modelData.at]: false })
                    Glyph { parent: row; visible: row.modelData.more; x: 5 + row.modelData.depth * 14; anchors.verticalCenter: parent.verticalCenter; name: "chevron-right"; size: 12; line: 2.4; color: row.chosen ? "#ffffff" : bar.look.quiet; rotation: row.modelData.open ? 90 : 0; TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; margin: 5; onTapped: contents.folds = Object.assign({}, contents.folds, { [row.modelData.at]: !row.modelData.open }) } }
                }
            }
            Scroller { anchors.fill: heads_; view: heads_ }
        }
    }

    // ---- notes, bookmarks, places that were found ----------------------------------------------------------------------------------------
    component Card: Item {                // a few lines that lead somewhere
        id: card
        property string where: ""
        property string body: ""
        property string foot: ""
        property color tint: "transparent"
        property bool chosen: false
        property int most: 3
        signal opened()
        signal menued(real x, real y)
        implicitHeight: words.implicitHeight + 12
        activeFocusOnTab: true
        Accessible.role: Accessible.ListItem
        Accessible.name: where + ". " + body.replace(/<[^>]*>/g, "")
        Keys.onReturnPressed: opened()
        Keys.onSpacePressed: opened()
        Rectangle { anchors { fill: parent; topMargin: 1; bottomMargin: 1 } radius: 8; color: card.chosen ? Qt.alpha(bar.look.accent, 0.2) : air.hovered ? bar.look.hover : "transparent"; border { width: card.activeFocus ? 2 : 0; color: bar.look.accent } }
        Rectangle { visible: card.tint.a > 0; x: 6; y: 9; width: 4; height: parent.height - 18; radius: 2; color: card.tint }
        Column {
            id: words
            x: card.tint.a > 0 ? 16 : 8
            y: 6
            width: parent.width - x - 8
            spacing: 1
            Text { width: parent.width; elide: Text.ElideRight; text: card.where; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 11 } }
            Text { width: parent.width; visible: text !== ""; wrapMode: Text.Wrap; maximumLineCount: card.most; elide: Text.ElideRight; textFormat: card.body.indexOf("<b>") >= 0 ? Text.StyledText : Text.PlainText; text: card.body; color: bar.look.text; font { family: bar.look.font; pixelSize: 12 } }
            Text { width: parent.width; visible: text !== ""; elide: Text.ElideRight; text: card.foot; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 10 } }
        }
        HoverHandler { id: air }
        TapHandler { onTapped: card.opened() }
        TapHandler { acceptedButtons: Qt.RightButton; onTapped: p => { const at = card.mapToItem(null, p.position.x, p.position.y); card.menued(at.x, at.y) } }
    }
    Loader {
        anchors { fill: parent; topMargin: 36 }
        active: bar.folio !== null && bar.side === "notes"
        sourceComponent: Item {
            Quiet { visible: notes.count === 0; text: "Highlights, notes and drawings appear here." }
            ListView {
                id: notes
                anchors.fill: parent
                clip: true
                model: bar.folio ? bar.folio.notes : []
                delegate: Card {
                    required property var modelData
                    readonly property var n: modelData
                    width: notes.width
                    where: (bar.space.pdf ? "Page " + bar.folio.labelOf(n.index) + ", " : bar.folio.count > 1 ? (n.index + 1) + ", " : "") + n.title.toLowerCase()
                    body: n.text
                    foot: [n.author, n.when && !isNaN(n.when) ? Qt.formatDateTime(n.when, "d MMM yyyy, hh:mm") : ""].filter(t => t).join(", ")
                    tint: n.colour
                    chosen: n.mark > 0 && bar.space.bench !== null && bar.space.bench.chosen > 0 && bar.space.bench.has(n.mark)
                    onOpened: { bar.space.setTable(false); bar.space.stage.reveal(n.index, n.box); if (n.mark > 0) bar.space.bench.choose(n.leaf, [n.mark]) }
                    onMenued: (x, y) => bar.space.popup([{ id: "copy", label: "Copy Text", off: !n.text || undefined }, n.mark > 0 ? { id: "edit", label: "Edit" } : { id: "adopt", label: "Make Editable" }, { line: true }, { id: "delete", label: "Delete", danger: true }], x, y, id => {
                        const f = bar.folio, b = bar.space.bench
                        if (id === "copy") bar.space.store.copy(n.text)
                        else if (id === "adopt") { const m = f.adopt(n.leaf, n.ref); if (m > 0) b.choose(n.leaf, [m]) }
                        else if (id === "delete" && n.ref) f.removeNote(n.leaf, n.ref)
                        else { bar.space.stage.reveal(n.index, n.box); b.choose(n.leaf, [n.mark]); if (id === "delete") b.remove(); else b.edit() }
                    })
                }
            }
            Scroller { anchors.fill: notes; view: notes }
        }
    }
    Loader {
        anchors { fill: parent; topMargin: 36 }
        active: bar.doc !== null && bar.side === "marks"
        sourceComponent: Item {
            Quiet { visible: marks.count === 0; text: "Press ⌘B to bookmark the current page." }
            ListView {
                id: marks
                anchors.fill: parent
                clip: true
                model: bar.space.now.bookmarks
                delegate: SideRow {
                    required property var modelData
                    width: marks.width
                    look: bar.look
                    glyph: "bookmark"
                    text: modelData.name
                    count: bar.folio.labelOf(modelData.index)
                    chosen: bar.folio.current === modelData.index
                    activeFocusOnTab: true
                    Accessible.role: Accessible.ListItem
                    Accessible.name: text
                    Keys.onReturnPressed: bar.space.jump(modelData.index)
                    onClicked: b => {
                        if (b === Qt.LeftButton) return bar.space.jump(modelData.index)
                        const p = mapToItem(null, width * 0.4, height), m = modelData
                        bar.space.popup([{ id: "name", label: "Rename…" }, { line: true }, { id: "drop", label: "Remove", danger: true }], p.x, p.y, id => { if (id === "drop") bar.doc.toggleMark(m.index); else bar.space.ask({ title: "Rename Bookmark", fields: [{ id: "name", label: "Name", value: m.name }], buttons: [{ id: "", label: "Cancel" }, { id: "ok", label: "Rename", accent: true }] }, (b, v) => { if (b && v.name.trim()) { bar.doc.marks = bar.doc.marks.map(x => x.leaf === m.leaf ? { leaf: x.leaf, name: v.name.trim() } : x); bar.doc.keep() } }) })
                    }
                }
            }
            Scroller { anchors.fill: marks; view: marks }
        }
    }
    Loader {
        anchors { fill: parent; topMargin: 36 }
        active: bar.folio !== null && bar.side === "found"
        sourceComponent: Item {
            id: found
            readonly property var finder: bar.folio ? bar.folio.finder : null
            function again() { if (finder && finder.text) bar.space.search(finder.text) }
            Flow {
                id: rules
                width: parent.width
                x: 4
                spacing: 4
                Repeater { model: [["case", "Aa", "Match Case"], ["words", "Words", "Whole Words"], ["accents", "é ≠ e", "Match Accents"]]; GlassButton { required property var modelData; height: 26; look: bar.space.plain; text: modelData[1]; hint: modelData[2]; Accessible.name: hint; on: bar.space.prefs[modelData[0]]; onClicked: { bar.space.prefer({ [modelData[0]]: !on }); found.again() } } }
            }
            Quiet { id: tells; y: rules.height; horizontalAlignment: Text.AlignLeft; text: !found.finder || !found.finder.text ? "Type to search." : found.finder.running ? "Searching…" : found.finder.count === 0 ? "No results." : found.finder.count === 1 ? "1 result" : found.finder.count + " results" }
            GlassButton { id: scan; visible: bar.space.now.reads && found.finder !== null && found.finder.count === 0; y: tells.y + tells.height + 8; anchors.horizontalCenter: parent.horizontalCenter; look: bar.space.plain; text: "Recognize Text"; onClicked: bar.space.run("read") }
            ListView {
                id: hits
                anchors { fill: parent; topMargin: rules.height + tells.height + 4 }
                clip: true
                model: found.finder
                delegate: Card {
                    required property int index
                    required property int at
                    required property string before
                    required property string text
                    required property string after
                    required property string label
                    width: hits.width
                    where: bar.space.pdf ? "Page " + label : label
                    readonly property var plain: t => t.replace(/&/g, "&amp;").replace(/</g, "&lt;")
                    body: plain(before) + "<b>" + plain(text) + "</b>" + plain(after)
                    chosen: found.finder.current === index
                    onOpened: { bar.space.setTable(false); if (found.finder.current === index) bar.space.hit(); else found.finder.current = index }
                }
                Connections { target: found.finder; function onCurrentChanged() { if (found.finder.current >= 0) hits.positionViewAtIndex(found.finder.current, ListView.Contain) } }
            }
            Scroller { anchors.fill: hits; view: hits }
        }
    }
    Text { visible: bar.folio === null; anchors.centerIn: parent; text: "No Document"; color: bar.look.quiet; font { family: bar.look.font; pixelSize: 12 } }
}
