pragma ComponentBehavior: Bound
import QtQuick
import QtQuick.Effects
import "../kit"
import "../look"
import "../look/Corner.js" as Corner
import "../look/FileIcons.js" as FileIcons
import "../physics"
import "../physics/Newton.js" as Newton
import "Ground.js" as Ground

// The files on the desktop. It only shows them and says what somebody wants; panels/Ground.qml does it. Each file moves to
// its place on a spring, and nothing here runs while nothing moves.
Item {
    id: ground
    required property var look
    property url wallpaper: ""
    property bool ready: false            // the folder has been read
    property var files: []                // of Stack.fileOf, in order
    property var kept: ({})               // { name: { c, r } }, where they were
    property bool ordered: false          // their order alone says where they are
    property rect area: Qt.rect(0, 0, width, height) // without the island and the Dock
    property var chosen: []               // names
    property string at: ""                // the one the arrow keys start from
    property string naming: ""            // the one that gets another name
    property bool carrying: false
    property bool awake: true             // it is there to be used, not only to be seen

    signal opened(var files)
    signal menuWanted(var files, real x, real y)
    signal wanted(string what, var files) // copy, paste, duplicate, trash, eject, info, folder, look, undo, redo
    signal placed(var places)             // everything that is there has a place
    signal carried(var places)            // by hand
    signal renamed(var file, string name)
    signal dropped(var urls, string into) // into: a folder that lies here, or ""
    signal emptied()                      // a click beside all of them

    readonly property var grid: Ground.gridOf({ x: area.x, y: area.y, w: area.width, h: area.height })
    readonly property var names: files.map(f => f.name)
    readonly property var places: Ground.arrange(names, kept, grid, ordered)
    readonly property var picked: files.filter(f => chosen.includes(f.name))
    function fileNamed(name) { return files.find(f => f.name === name) || null }
    function pick(name, more) {
        if (more) chosen = chosen.includes(name) ? chosen.filter(n => n !== name) : chosen.concat([name])
        else chosen = [name]
        at = name
    }
    function rename(name) { if (fileNamed(name) && !Ground.isDisk(name)) { pick(name); naming = name } }

    // ---- which of them there are ---------------------------------------------------------------
    ListModel { id: rows }
    property bool filled: false
    onNamesChanged: Qt.callLater(fill)   // the places first
    onReadyChanged: Qt.callLater(fill)
    onWidthChanged: Qt.callLater(fill)
    onCarryingChanged: Qt.callLater(fill)
    function fill() {
        if (!ready || width <= 0 || height <= 0 || carrying) return // the end of a drag is told to the file it began with, so that one stays until then
        for (let i = rows.count - 1; i >= 0; --i) if (!names.includes(rows.get(i).name)) rows.remove(i)
        const have = []
        for (let i = 0; i < rows.count; ++i) have.push(rows.get(i).name)
        for (const name of names) if (!have.includes(name)) rows.append({ name: name })
        filled = true
        const left = chosen.filter(n => names.includes(n))
        if (left.length !== chosen.length) chosen = left
        if (naming && !names.includes(naming)) naming = ""
        tell()
    }
    onPlacesChanged: Qt.callLater(tell)
    function tell() { if (filled && !ordered && names.some(n => !kept[n] || kept[n].c !== places[n].c || kept[n].r !== places[n].r)) placed(places) }

    // ---- keys -----------------------------------------------------------------------------------
    property string typed: ""
    Timer { id: typing; interval: 900; onTriggered: ground.typed = "" }
    Keys.onPressed: e => {
        const command = e.modifiers & Qt.ControlModifier, shift = e.modifiers & Qt.ShiftModifier, some = picked
        const arrow = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] }[e.key]
        e.accepted = true
        if (command && (e.key === Qt.Key_O || e.key === Qt.Key_Down)) { if (some.length) opened(some) }
        else if (command && e.key === Qt.Key_A) chosen = names.slice()
        else if (command && e.key === Qt.Key_C) { if (some.length) wanted("copy", some) }
        else if (command && e.key === Qt.Key_V) wanted("paste", [])
        else if (command && e.key === Qt.Key_Z) wanted(shift ? "redo" : "undo", [])
        else if (command && e.key === Qt.Key_D) { if (some.length) wanted("duplicate", some) }
        else if (command && e.key === Qt.Key_E) { if (some.length) wanted("eject", some) }
        else if (command && e.key === Qt.Key_I) { if (some.length) wanted("info", some) }
        else if (command && shift && e.key === Qt.Key_N) wanted("folder", [])
        else if (command && e.key === Qt.Key_Backspace) { if (some.length) wanted("trash", some) }
        else if (command) e.accepted = false
        else if (arrow) {
            const next = Ground.next(places, at, arrow[0], arrow[1])
            if (next && shift && chosen.length) { if (!chosen.includes(next)) chosen = chosen.concat([next]); at = next } else if (next) pick(next)
        }
        else if (e.key === Qt.Key_Return || e.key === Qt.Key_Enter) { if (some.length === 1) rename(some[0].name) }
        else if (e.key === Qt.Key_Space && !typed) { if (some.length) wanted("look", some) }
        else if (e.key === Qt.Key_Escape && chosen.length) chosen = []
        else if (e.text && e.text >= " " && e.key !== Qt.Key_Delete && e.key !== Qt.Key_Backspace) {
            typed += e.text.toLowerCase()
            typing.restart()
            const hit = names.slice().sort((a, b) => a.localeCompare(b)).find(n => Ground.shownAs(n).toLowerCase().startsWith(typed))
            if (hit) pick(hit)
        }
        else e.accepted = false
    }

    // ---- how light the wallpaper is, where a name stands on it -------------------------------------
    // The picture in 256 columns, each part of it as the light that comes from it (WCAG 2, relative luminance).
    // A screen that goes away has no width for a moment, and Mission Control ends so each time: a picture that keeps the shape of
    // that would be 400,000 rows high. There is nothing to measure then.
    readonly property bool there: width >= 64 && height >= 64
    readonly property int across: 256
    readonly property int down: there ? Math.max(1, Math.min(4 * across, Math.round(across * height / width))) : 1
    property var tones: null
    Image {
        id: small
        visible: false
        source: ground.there ? ground.wallpaper : ""
        sourceSize: Qt.size(ground.across, ground.down)
        fillMode: Image.PreserveAspectCrop
        onStatusChanged: if (status === Image.Ready) sheet.take(); else ground.tones = null
    }
    Canvas {
        id: sheet
        width: ground.across
        height: ground.down
        opacity: 0
        renderStrategy: Canvas.Immediate
        // A canvas reads its pictures on its own, by address and size.
        function take() { if (available && small.status === Image.Ready) { if (isImageLoaded(small.source)) requestPaint(); else loadImage(small.source, small.sourceSize) } }
        onAvailableChanged: take()
        onImageLoaded: requestPaint()
        // What is drawn is measured in points, what is read in dots of the screen: how many of them a point has, from a bar of 16.
        function scaleOf(c) {
            c.fillStyle = "#ffffff"
            c.fillRect(0, 0, width, 1)
            c.fillStyle = "#ff0000"
            c.fillRect(0, 0, 16, 1)
            const d = c.getImageData(0, 0, 128, 1).data
            let red = 0
            while (red < 128 && d[red * 4] > 128 && d[red * 4 + 1] < 128) ++red
            return red ? red / 16 : 1
        }
        onPaint: {
            if (!ground.there || small.status !== Image.Ready || !isImageLoaded(small.source)) return
            const c = getContext("2d"), dots = scaleOf(c), scale = Math.max(width / small.implicitWidth, height / small.implicitHeight), w = small.implicitWidth * scale, h = small.implicitHeight * scale
            c.save()
            c.scale(1 / dots, 1 / dots)
            c.drawImage(small, (width - w) / 2, (height - h) / 2, w, h)
            c.restore()
            const d = c.getImageData(0, 0, width, height).data, linear = v => { v /= 255; return v <= 0.04045 ? v / 12.92 : Math.pow((v + 0.055) / 1.055, 2.4) }, tones = []
            for (let i = 0; i < d.length; i += 4) tones.push(0.2126 * linear(d[i]) + 0.7152 * linear(d[i + 1]) + 0.0722 * linear(d[i + 2]))
            ground.tones = tones
        }
    }
    function letters(x, y, w, h) {        // which letters can be read there: see Ground.letters
        // Only the rows and columns that are there: across / width has no end when there is no width.
        const k = across / width, lights = [], within = (v, most) => Math.max(0, Math.min(most - 1, Math.floor(v)))
        if (there && tones && tones.length === across * down)
            for (let r = within(y * k, down), last = within((y + h) * k, down); r <= last; ++r) for (let c = within(x * k, across), end = within((x + w) * k, across); c <= end; ++c)
                lights.push(tones[r * across + c])
        return Ground.letters(lights)
    }
    function dark(x, y, w, h) { return letters(x, y, w, h).dark }

    // ---- beside the files --------------------------------------------------------------------------
    MouseArea {
        id: beside
        property point from
        property var before: []
        anchors.fill: parent
        enabled: ground.awake
        acceptedButtons: Qt.LeftButton | Qt.RightButton
        onPressed: m => {
            const more = m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)
            ground.forceActiveFocus()
            ground.naming = ""
            before = more ? ground.chosen : []
            if (!more) ground.chosen = []
            from = Qt.point(m.x, m.y)
            if (m.button === Qt.RightButton) ground.menuWanted([], m.x, m.y)
        }
        onPositionChanged: m => {
            if (!(pressedButtons & Qt.LeftButton)) return
            const x = Math.max(0, Math.min(width, m.x)), y = Math.max(0, Math.min(height, m.y))
            frame.x = Math.min(from.x, x); frame.y = Math.min(from.y, y)
            frame.width = Math.abs(x - from.x); frame.height = Math.abs(y - from.y)
            if (frame.width + frame.height < 6) return
            frame.visible = true
            const hit = Ground.touched(ground.places, ground.grid, { x: frame.x, y: frame.y, w: frame.width, h: frame.height })
            ground.chosen = before.filter(n => !hit.includes(n)).concat(hit.filter(n => !before.includes(n)))
        }
        onReleased: m => { if (!frame.visible && m.button === Qt.LeftButton && !before.length) ground.emptied(); frame.visible = false }
        onCanceled: frame.visible = false
    }

    // ---- the files -----------------------------------------------------------------------------------
    property string under: ""             // the folder that would take what is carried
    Repeater {
        model: rows
        Item {
            id: one
            required property string name
            required property int index
            readonly property var file: ground.fileNamed(name)
            readonly property var cell: Ground.at(ground.grid, ground.places[name] || { c: 0, r: 0 })
            readonly property bool on: ground.chosen.includes(name)
            readonly property bool named: ground.naming === name
            width: Ground.WIDE
            height: Ground.HIGH
            x: toX.value
            y: toY.value
            z: named ? 2 : on ? 1 : 0
            opacity: ground.carrying && on ? 0.35 : 1
            scale: born.value * (1 + grows.value)
            transformOrigin: Item.Center
            Body { id: toX; size: 130; goal: one.cell.x }
            Body { id: toY; size: 130; goal: one.cell.y }
            Body { id: born; size: 90; material: Newton.GEL; fine: 0.002; goal: 1 }
            Body { id: grows; size: 70; material: Newton.RUBBER; fine: 0.001; goal: ground.under === one.name ? 0.09 : 0 }
            Component.onCompleted: if (ground.filled) { born.jump(0); born.goal = 1 }

            Accessible.role: Accessible.ListItem
            Accessible.name: Ground.shownAs(name)
            Accessible.selected: on

            Rectangle {
                x: (parent.width - width) / 2
                y: 2
                width: Ground.ICON + 10
                height: width
                visible: one.on || ground.under === one.name
                radius: Corner.free(width)
                color: words.dark ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.22)
            }
            FilePicture { id: face; x: (parent.width - width) / 2; y: 7; size: Ground.ICON; look: ground.look; file: one.file }
            Rectangle {
                visible: one.on && !one.named
                anchors.centerIn: words
                width: words.contentWidth + 10
                height: words.contentHeight + 2
                radius: Corner.free(18)
                color: ground.look.accent
            }
            component Words: Text {
                width: Ground.WIDE - 6
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.Wrap
                maximumLineCount: 2
                elide: Text.ElideRight
                lineHeight: 0.95
                text: Ground.shownAs(one.name)
                font { family: ground.look.font; pixelSize: 12; weight: Font.Medium }
            }
            // A glow of the other shade around the letters, and where a bright line of the wallpaper crosses them as much of it as
            // they need there.
            Repeater {
                model: one.on || one.named || words.veil ? 0 : [[0, 1], [0, -0.5], [0.8, 0.3], [-0.8, 0.3]]
                Words { required property var modelData; x: words.x + modelData[0]; y: words.y + modelData[1]; color: words.dark ? Qt.rgba(1, 1, 1, 0.3) : Qt.rgba(0, 0, 0, 0.34) }
            }
            Loader {
                active: words.veil > 0 && !one.on && !one.named
                x: words.x
                y: words.y
                sourceComponent: Item {
                    width: words.width
                    height: words.height
                    opacity: Math.min(1, words.veil * 1.15)     // the blur below takes a little of it
                    layer.enabled: true
                    layer.effect: MultiEffect { blurEnabled: true; blurMax: 6; blur: 1 }
                    Repeater {
                        model: 12                               // the letters, 2.5 px thicker all around
                        Words { required property int index; x: 2.5 * Math.cos(index * Math.PI / 6); y: 2.5 * Math.sin(index * Math.PI / 6); color: words.dark ? "#ffffff" : "#000000" }
                    }
                }
            }
            Words {
                id: words
                readonly property var fit: ground.letters(one.cell.x + (one.width - contentWidth) / 2, one.cell.y + y, contentWidth, contentHeight)
                readonly property bool dark: fit.dark
                readonly property real veil: fit.veil
                x: 3
                y: Ground.ICON + 13
                visible: !one.named
                color: one.on ? "#ffffff" : dark ? "#101012" : "#ffffff"
            }

            MouseArea {
                id: hand
                property bool alone: false     // it was the only one before this press
                property bool more: false
                x: 14
                y: 0
                width: parent.width - 28
                height: words.y + words.contentHeight + 4
                enabled: ground.awake && !one.named
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onPressed: m => {
                    ground.forceActiveFocus()
                    ground.naming = ""
                    slow.stop()
                    alone = ground.chosen.length === 1 && one.on
                    more = m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)
                    if (more && m.button === Qt.LeftButton) ground.pick(one.name, true); else if (!one.on) ground.pick(one.name)
                    ground.at = one.name
                    from = mapToItem(ground, m.x, m.y)
                    if (m.button === Qt.RightButton) { const p = mapToItem(ground, m.x, m.y); ground.menuWanted(ground.picked, p.x, p.y) }
                }
                property point from
                onClicked: m => {
                    if (m.button !== Qt.LeftButton || more) return
                    if (alone && m.y > words.y - hand.y) slow.restart(); else ground.chosen = [one.name]
                }
                onDoubleClicked: m => { slow.stop(); if (m.button === Qt.LeftButton) ground.opened(ground.picked) }
                Timer { id: slow; interval: Qt.styleHints.mouseDoubleClickInterval + 100; onTriggered: if (one.on && !hand.drag.active) ground.rename(one.name) }
                drag.target: ghost
                drag.threshold: 6
                Item {
                    id: ghost
                    readonly property var all: ground.picked.length ? ground.picked : one.file ? [one.file] : []
                    Drag.active: hand.drag.active
                    Drag.dragType: Drag.Automatic
                    Drag.supportedActions: Qt.CopyAction | Qt.MoveAction | Qt.LinkAction
                    Drag.mimeData: ({ "text/uri-list": all.map(f => f.url + "\r\n").join(""), "text/plain": all.map(f => f.path).join("\n") })
                    Drag.imageSource: all.length ? FileIcons.pile(all, ground.look.dark, ground.look.accent) : ""
                    Drag.imageSourceSize: Qt.size(64, 64)
                    Drag.hotSpot: Qt.point(32, 32)
                    Drag.onDragStarted: { slow.stop(); ground.carriedFrom = hand.from; ground.carrying = true }
                    Drag.onDragFinished: ground.carrying = false
                }
            }

            Loader {
                active: one.named
                anchors { horizontalCenter: parent.horizontalCenter; top: words.top; topMargin: -3 }
                sourceComponent: Rectangle {
                    width: Math.max(70, Math.min(220, field.contentWidth + 18))
                    height: 24
                    radius: Corner.free(height)
                    color: ground.look.dark ? "#1e1e20" : "#ffffff"
                    border { width: 2; color: Ground.wrongName(field.text.trim()) ? ground.look.red : ground.look.accent }
                    TextInput {
                        id: field
                        property bool over: false
                        function end(yes) {
                            if (over) return
                            over = true
                            const to = text.trim(), file = one.file
                            ground.naming = ""
                            ground.forceActiveFocus()
                            if (yes && file && to !== file.name && !Ground.wrongName(to)) ground.renamed(file, to)
                        }
                        anchors { fill: parent; leftMargin: 8; rightMargin: 8 }
                        verticalAlignment: TextInput.AlignVCenter
                        horizontalAlignment: contentWidth < width ? TextInput.AlignHCenter : TextInput.AlignLeft
                        clip: true
                        text: one.name
                        color: ground.look.text
                        selectionColor: ground.look.accent
                        selectedTextColor: "#ffffff"
                        font { family: ground.look.font; pixelSize: 12 }
                        Component.onCompleted: { forceActiveFocus(); select(0, Ground.stem(one.name, one.file && one.file.folder)) }
                        onActiveFocusChanged: if (!activeFocus) end(true)
                        Keys.onReturnPressed: end(true)
                        Keys.onEnterPressed: end(true)
                        Keys.onEscapePressed: end(false)
                        Keys.onPressed: e => {     // as in any text: Command to the start of the line, Option a word
                            if (e.key !== Qt.Key_Backspace || !(e.modifiers & (Qt.ControlModifier | Qt.AltModifier))) return
                            const to = e.modifiers & Qt.AltModifier ? text.slice(0, cursorPosition).replace(/[^\s]*\s*$/, "").length : 0
                            e.accepted = true
                            if (selectedText) remove(selectionStart, selectionEnd); else remove(to, cursorPosition)
                        }
                    }
                }
            }
        }
    }

    // ---- what is dropped here ----------------------------------------------------------------------------
    property point carriedFrom
    function folderAt(x, y) {
        return names.find(n => { const p = Ground.at(grid, places[n]), f = fileNamed(n); return f && f.folder && !(carrying && chosen.includes(n)) && x > p.x + 14 && x < p.x + Ground.WIDE - 14 && y > p.y && y < p.y + Ground.HIGH - 10 }) || ""
    }
    function drop(x, y, urls) {
        const into = folderAt(x, y)
        under = ""
        if (into) dropped(urls, fileNamed(into).path)
        else if (carrying) carried(Ground.carry(chosen, places, grid, x - carriedFrom.x, y - carriedFrom.y))
        else dropped(urls, "")
    }
    DropArea {
        anchors.fill: parent
        enabled: ground.awake
        keys: ["text/uri-list"]
        onPositionChanged: d => ground.under = ground.folderAt(d.x, d.y)
        onExited: ground.under = ""
        onDropped: d => { ground.drop(d.x, d.y, d.urls.map(String)); d.accept(Qt.CopyAction) }
    }
    Rectangle { id: frame; visible: false; z: 5; color: Qt.rgba(0.5, 0.5, 0.5, 0.22); border { width: 1; color: Qt.rgba(1, 1, 1, 0.6) } }
}
