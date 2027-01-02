pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "Signs.js" as Signs

// The drawer at the left: what comes next, and the chapters of what plays.
Item {
    id: drawer
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    property bool chapters: false         // else the list

    Row {
        id: keys
        spacing: 0
        component Key: GlassButton { look: drawer.look; flat: true; width: 32 }
        Key { glyph: "list"; hint: "Playlist"; on: !drawer.chapters; onClicked: drawer.chapters = false }
        Key { glyph: "bookmark"; hint: "Chapters"; enabled: drawer.player.chapters.length > 0; on: drawer.chapters; onClicked: drawer.chapters = true }
        Item { width: Math.max(0, drawer.width - 6 * 32); height: 1 }
        Key { glyph: "plus"; hint: "Add to Playlist"; onClicked: drawer.theatre.run("add") }
        Key { glyph: "shuffle"; hint: "Shuffle"; on: drawer.player.shuffle; onClicked: drawer.theatre.run("shuffle") }
        Key { glyph: "repeat"; hint: drawer.player.loop === "one" ? "Repeats This One" : drawer.player.loop === "all" ? "Repeats All" : "Repeat"; on: drawer.player.loop !== ""; onClicked: drawer.player.loop = drawer.player.loop === "" ? "all" : drawer.player.loop === "all" ? "one" : ""
            Text { visible: drawer.player.loop === "one"; anchors.centerIn: parent; text: "1"; color: "#ffffff"; font { family: drawer.look.font; pixelSize: 8; weight: Font.Bold } }
        }
        Key { id: more; glyph: "ellipsis"; hint: "List"; onClicked: { const p = more.mapToItem(null, 0, 36); drawer.theatre.popup([{ id: "save-list", label: "Save List…", off: !drawer.player.list.length || undefined }, { id: "clear-list", label: "Remove All but This", off: drawer.player.list.length < 2 || undefined }], p.x, p.y, drawer.theatre.run) } }
    }

    ListView {
        id: list
        visible: !drawer.chapters
        anchors { left: parent.left; right: parent.right; top: keys.bottom; topMargin: 8; bottom: parent.bottom }
        clip: true
        model: drawer.player.list
        currentIndex: drawer.player.index
        highlightFollowsCurrentItem: false
        onCurrentIndexChanged: follow.restart()
        Timer { id: follow; interval: 0; onTriggered: if (list.currentIndex >= 0) list.positionViewAtIndex(list.currentIndex, ListView.Contain) } // unlike Qt.callLater, it goes with the list
        activeFocusOnTab: true
        property int marked: -1           // by the keyboard
        Keys.onDownPressed: marked = Math.min(count - 1, marked + 1)
        Keys.onUpPressed: marked = Math.max(0, marked - 1)
        Keys.onReturnPressed: drawer.theatre.pick(marked)
        Keys.onDeletePressed: drawer.theatre.drop(marked)
        property int carried: -1
        property int goal: -1
        delegate: Item {
            id: row
            required property var modelData
            required property int index
            readonly property bool now: index === drawer.player.index
            width: list.width
            height: 34
            z: list.carried === index ? 2 : 0
            Rectangle { anchors { fill: parent; bottomMargin: 2 } radius: 8; color: row.now ? drawer.look.accent : over.hovered || list.carried === row.index || list.activeFocus && list.marked === row.index ? drawer.look.hover : "transparent" }
            Rectangle { visible: list.goal === row.index && list.carried >= 0 && list.carried !== row.index; width: parent.width; height: 2; radius: 1; y: list.goal > list.carried ? parent.height - 2 : -1; color: drawer.look.accent }
            Glyph { id: mark; x: 8; y: 9; name: row.modelData.remote ? "globe" : row.modelData.sound ? "music" : "film"; size: 14; line: 2; color: row.now ? "#ffffff" : drawer.look.quiet }
            Text { anchors { left: mark.right; leftMargin: 8; right: time.left; rightMargin: 6 } y: 8; textFormat: Text.PlainText; text: row.modelData.title; elide: Text.ElideRight; color: row.now ? "#ffffff" : drawer.look.text; font { family: drawer.look.font; pixelSize: 13 } }
            Text { id: time; anchors { right: parent.right; rightMargin: 8 } y: 10; visible: !gone.visible; text: row.modelData.length > 0 ? photon.clock(row.modelData.length) : ""; color: row.now ? "#ffffff" : drawer.look.quiet; font { family: drawer.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
            Glyph { id: gone; anchors { right: parent.right; rightMargin: 9 } y: 9; visible: over.hovered && list.carried < 0; name: "x"; size: 14; line: 2.4; color: row.now ? "#ffffff" : drawer.look.quiet; TapHandler { onTapped: drawer.theatre.drop(row.index) } }
            HoverHandler { id: over }
            TapHandler { onTapped: { list.marked = row.index; drawer.theatre.pick(row.index) } }
            DragHandler {
                target: null
                xAxis.enabled: false
                onActiveChanged: {
                    if (active) { list.carried = row.index; list.goal = row.index } else { if (list.goal !== list.carried) drawer.player.shift(list.carried, list.goal); list.carried = list.goal = -1 }
                }
                onActiveTranslationChanged: if (active) list.goal = Math.max(0, Math.min(list.count - 1, row.index + Math.round(activeTranslation.y / row.height)))
            }
        }
        Text { visible: list.count === 0; anchors.centerIn: parent; text: "Nothing here"; color: drawer.look.quiet; font { family: drawer.look.font; pixelSize: 13 } }
    }
    Scroller { anchors.fill: list; view: list; visible: list.visible }

    ListView {
        id: parts
        visible: drawer.chapters
        anchors.fill: list
        clip: true
        model: drawer.player.chapters
        activeFocusOnTab: true
        delegate: Item {
            id: part
            required property var modelData
            required property int index
            readonly property bool now: index === drawer.player.chapter
            width: parts.width
            height: 56
            Rectangle { anchors { fill: parent; bottomMargin: 2 } radius: 8; color: part.now ? drawer.look.accent : there.hovered ? drawer.look.hover : "transparent" }
            Rectangle {
                id: still
                visible: drawer.player.film && !drawer.player.remote
                x: 6
                y: 5
                width: visible ? 78 : 0
                height: 44
                radius: 5
                color: drawer.look.hover
                Image { anchors.fill: parent; asynchronous: true; fillMode: Image.PreserveAspectCrop; source: still.visible ? photon.still(drawer.player.path, part.modelData.time + 1, 88) : "" }
                Corners { anchors.fill: parent; radius: 5; page: part.now ? drawer.look.accent : there.hovered ? Qt.tint(drawer.theatre.frame.look.dark ? "#29292c" : "#f2f2f5", drawer.look.hover) : drawer.theatre.frame.look.dark ? "#29292c" : "#f2f2f5" }
            }
            Text { anchors { left: still.right; leftMargin: 9; right: parent.right; rightMargin: 8 } y: 10; textFormat: Text.PlainText; text: part.modelData.title; elide: Text.ElideRight; color: part.now ? "#ffffff" : drawer.look.text; font { family: drawer.look.font; pixelSize: 13 } }
            Text { anchors { left: still.right; leftMargin: 9 } y: 28; text: photon.clock(part.modelData.time); color: part.now ? "#ffffff" : drawer.look.quiet; font { family: drawer.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
            HoverHandler { id: there }
            TapHandler { onTapped: drawer.player.go(part.modelData.time) }
        }
    }
    Scroller { anchors.fill: parts; view: parts; visible: parts.visible }
}
