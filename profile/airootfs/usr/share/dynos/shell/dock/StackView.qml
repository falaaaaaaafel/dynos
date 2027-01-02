pragma ComponentBehavior: Bound
import QtQuick
import "../kit"
import "../look"
import "../look/Corner.js" as Corner
import "../look/FileIcons.js" as FileIcons
import "../physics"
import "../physics/Newton.js" as Newton
import "Stack.js" as Stack

// The files of a folder in the Dock: a fan that springs up from its icon, each on its own spring, or a grid or a list, into which the
// icon itself turns. Everything goes back into the icon.
Item {
    id: stack
    required property var look
    required property var plain           // for what lies on the pane
    property var files: []                // of Stack.fileOf, in order
    property string wanted: "auto"
    property string title: ""
    property bool folder: true            // false: a group of apps, which no window of Vault shows
    property string edge: "bottom"
    property rect from: Qt.rect(0, 0, 0, 0) // the icon in the Dock
    property real ceiling: 60               // what is above belongs to the island
    property bool open: false
    property int at: -1                   // the one the keys are on; files.length: the folder itself
    property bool carrying: false         // a file is being dragged out

    signal chosen(var file)
    signal folderChosen()
    signal menuWanted(var file, real x, real y)
    signal cancelled()

    readonly property bool upright: edge !== "bottom"
    readonly property real high: (upright ? height : from.y) - ceiling - 24
    readonly property string view: Stack.viewOf(wanted, files.length, upright, high)
    readonly property alias pane: board.pane
    readonly property int shown: view === "fan" ? Math.min(files.length, Stack.fits(high)) : files.length
    readonly property bool there: open || leaving.running || board.there // what is on its way back is still to be seen
    // The part of it in which everything happens, without shadows: the panel is no larger than that (panels/Stack.qml).
    readonly property var reach: {
        if (view !== "fan") return { left: Math.min(board.x, from.x), top: Math.min(board.y, from.y), right: Math.max(board.x + board.width, from.x + from.width), bottom: Math.max(board.y + board.height, from.y + from.height) }
        const tip = Stack.along(Stack.FIRST + shown * Stack.STEP, lean), x = from.x + from.width / 2, half = Stack.ICON / 2, words = 12 + 250 + 22
        const turned = words * Math.sin(Math.abs(tip.turn) * Math.PI / 180) // the names turn with the blade
        return { left: x + Math.min(0, tip.x) - half - (wordsLeft ? words : 0), top: from.y - tip.y - half - turned, right: x + Math.max(0, tip.x) + half + (wordsLeft ? 0 : words), bottom: from.y + half + turned }
    }

    onOpenChanged: { at = -1; if (open) { board.outOf(from); forceActiveFocus() } else leaving.restart() }
    Timer { id: leaving; interval: stack.view === "fan" ? 260 : 1 }

    readonly property int across: view === "grid" ? grid.columns : 1
    function move(by) { const most = stack.files.length; at = at < 0 ? 0 : Math.max(0, Math.min(view === "fan" ? shown : most - 1, at + by)); if (view !== "fan") grid.show(at) }
    Keys.onPressed: e => {
        const up = view === "fan" ? 1 : -across
        e.accepted = true
        if (e.key === Qt.Key_Escape) cancelled()
        else if (e.key === Qt.Key_Up) move(up)
        else if (e.key === Qt.Key_Down) move(-up)
        else if (e.key === Qt.Key_Right && view === "grid") move(1)
        else if (e.key === Qt.Key_Left && view === "grid") move(-1)
        else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space) { if (at >= 0 && at < shown) chosen(files[at]); else if (folder) folderChosen() }
        else e.accepted = false
    }

    // A file can be dragged out, into a window or onto another icon of the Dock.
    component Hold: MouseArea {
        id: hold
        required property var of
        property var file: null
        property int number: -1
        signal tapped()
        hoverEnabled: true
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onEntered: hold.of.at = number
        onExited: if (hold.of.at === number) hold.of.at = -1
        onClicked: m => {
            if (m.button === Qt.RightButton) menuHere(m.x, m.y); else tapped()
        }
        function menuHere(x, y) { const p = mapToItem(hold.of, x, y); if (file) hold.of.menuWanted(file, p.x, p.y) }
        drag.target: file && !file.app ? ghost : null
        drag.threshold: 6
        Item {
            id: ghost
            Drag.active: hold.drag.active
            Drag.dragType: Drag.Automatic
            Drag.supportedActions: Qt.CopyAction | Qt.MoveAction | Qt.LinkAction
            Drag.mimeData: hold.file ? { "text/uri-list": hold.file.url + "\r\n", "text/plain": hold.file.path } : ({})
            Drag.imageSource: hold.file ? FileIcons.of(hold.file, 64, "", hold.of.look.dark, hold.of.look.accent) : ""
            Drag.imageSourceSize: Qt.size(64, 64)
            Drag.hotSpot: Qt.point(32, 32)
            Drag.onDragStarted: hold.of.carrying = true
            Drag.onDragFinished: { hold.of.carrying = false; hold.of.cancelled() }
        }
    }

    // ---- the fan ---------------------------------------------------------------------------
    readonly property real lean: from.x + from.width / 2 + Stack.along(high, 1).x + 60 < width ? 1 : -1
    readonly property bool wordsLeft: from.x > 330
    Repeater {
        model: stack.view === "fan" ? stack.shown + 1 : 0
        Item {
            id: blade
            required property int index
            readonly property var file: index < stack.shown ? stack.files[index] : null
            readonly property real far: Stack.FIRST + index * Stack.STEP
            readonly property var place: Stack.along(far * way.value, stack.lean)
            readonly property bool on: stack.at === index
            x: stack.from.x + stack.from.width / 2 + place.x
            y: stack.from.y - place.y
            z: -index
            rotation: place.turn
            opacity: Math.max(0, Math.min(1, way.value * 2.5))
            visible: opacity > 0
            scale: 0.6 + 0.4 * Math.min(1, Math.max(0, way.value))
            Body { id: way; size: 60 + blade.far; material: Newton.GLASS; fine: 0.002 }
            Component.onCompleted: { way.jump(0); way.goal = Qt.binding(() => stack.open ? 1 : 0) }

            FilePicture { look: stack.look; visible: blade.file !== null; anchors.centerIn: parent; size: Stack.ICON; file: blade.file; Hold { of: stack; anchors.fill: parent; anchors.margins: -4; file: blade.file; number: blade.index; onTapped: stack.chosen(blade.file) } }
            Pane {                        // the last one opens the folder
                visible: blade.file === null
                anchors.centerIn: parent
                width: 34
                height: 34
                radius: 17
                extra: true
                look: stack.look
                shadow: 0.2
                Glyph { anchors.centerIn: parent; name: "arrow-up-right"; size: 18; color: stack.look.text }
                Hold { of: stack; anchors.fill: parent; number: blade.index; onTapped: stack.folderChosen() }
            }
            Pane {
                id: label
                extra: true
                look: stack.look
                width: words.width + 22
                height: 26
                radius: 9
                x: stack.wordsLeft ? -Stack.ICON / 2 - 12 - width : Stack.ICON / 2 + 12
                y: -height / 2
                Rectangle { anchors.fill: parent; visible: blade.on; radius: parent.corner; color: stack.look.accent }
                Text {
                    id: words
                    anchors.centerIn: parent
                    width: Math.min(implicitWidth, 250)
                    elide: Text.ElideMiddle
                    textFormat: Text.PlainText
                    text: blade.file ? blade.file.name : stack.files.length > stack.shown ? stack.files.length - stack.shown + " More in Vault" : "Open in Vault"
                    color: blade.on ? "#ffffff" : stack.look.text
                    font { family: stack.look.font; pixelSize: 13 }
                }
                Hold { of: stack; anchors.fill: parent; file: blade.file; number: blade.index; onTapped: if (blade.file) stack.chosen(blade.file); else stack.folderChosen() }
            }
        }
    }

    // ---- the grid and the list -----------------------------------------------------------
    MorphPane {
        id: board
        open: stack.open && stack.view !== "fan"
        visible: there && !stack.carrying
        look: stack.look
        corner: Corner.WINDOW
        readonly property real pad: 14
        width: grid.columns * grid.cellWidth + 2 * pad
        height: head.height + Math.min(Math.max(1, Math.ceil(stack.files.length / grid.columns)) * grid.cellHeight, grid.room) + pad
        x: Math.max(12, Math.min(stack.width - width - 12, stack.edge === "left" ? stack.from.x + stack.from.width + 20 : stack.edge === "right" ? stack.from.x - width - 20 : stack.from.x + stack.from.width / 2 - width / 2))
        y: stack.upright ? Math.max(stack.ceiling, Math.min(stack.height - height - 12, stack.from.y + stack.from.height / 2 - height / 2)) : stack.from.y - 18 - height
        MouseArea { anchors.fill: parent } // a click on the pane is not one beside it
        Item {
            id: head
            width: parent.width
            height: 56
            Text {
                anchors { left: parent.left; leftMargin: 26; verticalCenter: parent.verticalCenter }
                textFormat: Text.PlainText
                text: stack.title
                color: stack.look.text
                font { family: stack.look.font; pixelSize: 15; weight: Font.DemiBold }
            }
            GlassButton { visible: stack.folder; anchors { right: parent.right; rightMargin: 16; verticalCenter: parent.verticalCenter } look: stack.plain; glyph: "arrow-up-right"; text: "Open in Vault"; onClicked: stack.folderChosen() }
        }
        Text {
            visible: stack.files.length === 0
            anchors { horizontalCenter: parent.horizontalCenter; top: head.bottom; topMargin: 34 }
            text: "Nothing here yet"
            color: stack.look.quiet
            font { family: stack.look.font; pixelSize: 13 }
        }
        GridView {
            id: grid
            readonly property bool list: stack.view === "list"
            readonly property int columns: list ? 1 : Stack.columns(Math.max(3, stack.files.length), Math.min(860, stack.width - 80), 560)
            readonly property real room: Math.max(cellHeight, Math.min(stack.high - head.height - board.pad - 18, 560))
            function show(i) { const row = Math.floor(i / columns) * cellHeight; if (row < contentY) roll.glideTo(row); else if (row + cellHeight > contentY + height) roll.glideTo(row + cellHeight - height) }
            x: board.pad
            y: head.height
            width: columns * cellWidth
            height: board.height - head.height - board.pad
            cellWidth: list ? 330 : Stack.CELL
            cellHeight: list ? 34 : Stack.CELL
            clip: true
            model: board.there ? stack.files.length : 0 // also while one is carried: that one is told when it ends
            delegate: Item {
                id: cell
                required property int index
                readonly property var file: stack.files[index] || null
                readonly property bool on: stack.at === index
                width: grid.cellWidth
                height: grid.cellHeight
                Rectangle {
                    anchors { fill: parent; margins: grid.list ? 1 : 3 }
                    radius: Corner.free(height)
                    color: cell.on ? grid.list ? stack.look.accent : stack.look.hover : "transparent"
                }
                FilePicture { id: face; look: stack.look; size: grid.list ? 24 : 58; file: cell.file; x: grid.list ? 12 : (parent.width - width) / 2; y: grid.list ? 5 : 11 }
                Text {
                    x: grid.list ? 46 : 8
                    y: grid.list ? 0 : 72
                    width: parent.width - x - 8
                    height: grid.list ? parent.height : 32
                    verticalAlignment: grid.list ? Text.AlignVCenter : Text.AlignTop
                    horizontalAlignment: grid.list ? Text.AlignLeft : Text.AlignHCenter
                    textFormat: Text.PlainText
                    text: cell.file ? cell.file.name : ""
                    // Two lines among icons, where the ending is on the picture; in a list the ending has to stay.
                    wrapMode: grid.list ? Text.NoWrap : Text.Wrap
                    maximumLineCount: grid.list ? 1 : 2
                    elide: grid.list ? Text.ElideMiddle : Text.ElideRight
                    color: cell.on && grid.list ? "#ffffff" : stack.look.text
                    font { family: stack.look.font; pixelSize: grid.list ? 13 : 12 }
                }
                Hold { of: stack; anchors.fill: parent; file: cell.file; number: cell.index; onTapped: stack.chosen(cell.file) }
            }
        }
        Scroller { id: roll; anchors.fill: grid; view: grid }
    }
}
