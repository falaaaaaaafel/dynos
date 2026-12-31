pragma ComponentBehavior: Bound
import QtQuick
import "../kit"
import "../look"
import "../look/Corner.js" as Corner
import "../physics"
import "../physics/Newton.js" as Newton
import "Ground.js" as Ground
import "Piles.js" as Piles

// The files on the desktop. It only shows them and says what somebody wants; panels/Ground.qml does it. Each file moves to
// its place on a spring, and nothing here runs while nothing moves. With stacks they lie in piles (Piles.js): a file is the same
// picture in a pile, on its way and in its own place, so nothing is ever put in the place of something else.
Item {
    id: ground
    required property var look
    property url wallpaper: ""
    property bool ready: false            // the folder has been read
    property var files: []                // of Stack.fileOf, in order
    property var kept: ({})               // { name: { c, r } }, where they were
    property bool ordered: false          // their order alone says where they are
    property string stacks: ""            // in piles by their kind, added, modified, size or tag; "": each by itself
    property real today: Piles.dayOf(Date.now()) // when this day began, for piles by date
    property rect area: Qt.rect(0, 0, width, height) // without the island and the Dock
    property var chosen: []               // names
    property string at: ""                // the one the arrow keys start from
    property string naming: ""            // the one that gets another name
    property bool carrying: false
    property bool awake: true             // it is there to be used, not only to be seen

    signal opened(var files)
    signal menuWanted(var files, real x, real y, var pile) // pile: { key, name, open, fixed } if it is about all of one
    signal wanted(string what, var files) // copy, paste, duplicate, trash, eject, info, folder, look, show, undo, redo
    signal placed(var places)             // everything that is there has a place
    signal carried(var places)            // by hand
    signal pinned(var places)             // piles and disks: { key: { c, r } }, only those that were carried
    signal renamed(var file, string name)
    signal dropped(var urls, string into) // into: a folder that lies here, or ""
    signal emptied()                      // a click beside all of them

    readonly property var grid: Ground.gridOf({ x: area.x, y: area.y, w: area.width, h: area.height })
    readonly property var byName: { const all = {}; for (const f of files) all[f.name] = f; return all }
    function fileNamed(name) { return byName[name] || null }
    // What lies there by itself, and what lies in a pile: see Piles.lay.
    readonly property var sections: stacks ? Piles.sectionsOf(files.filter(f => !f.disk), stacks, today) : []
    property var openPiles: []            // keys, the last opened at the end
    readonly property var laid: {
        if (stacks) return Piles.lay(grid, files.filter(f => f.disk).map(f => f.name), sections, openPiles, ordered ? pins : kept)
        const all = files.map(f => f.name)
        return { places: Ground.arrange(all, kept, grid, ordered), names: all, heads: {}, open: {}, inside: {}, rest: {} }
    }
    readonly property var pins: { const own = {}; for (const n in kept) if (Piles.isPile(n)) own[n] = kept[n]; return own }
    readonly property var names: laid.names
    readonly property var places: laid.places
    // The files that are meant: a pile means all of its own, and while it is turned through the one on top.
    readonly property var picked: {
        const all = {}
        for (const n of chosen) if (!Piles.isPile(n)) all[n] = true; else for (const f of heaps[n] && heaps[n].showing ? [heaps[n].showing] : laid.rest[n] || (sectionNamed(n) || { files: [] }).files) all[f] = true
        return files.filter(f => all[f.name])
    }
    // What moves at once goes the same part of its way at the same time: two that lie apart before and after are apart all the way.
    // The one that goes furthest says how long it takes, as in the Dock's fan.
    property var gone: null               // the places of which `reach` is
    property real reach: 130
    function reachOf() {
        if (gone === laid) return reach
        const spot = (l, n) => l.places[n] || l.places[l.inside[n]]
        let far = 0
        if (gone) for (const n of names.concat(Object.keys(laid.inside), Object.keys(gone.inside))) {
            const a = spot(gone, n), b = spot(laid, n)
            if (a && b) { const p = Ground.at(grid, a), q = Ground.at(grid, b); far = Math.max(far, Math.hypot(p.x - q.x, p.y - q.y)) }
        }
        gone = laid
        return reach = 130 + far
    }
    function sectionNamed(key) { return sections.find(s => s.key === key && s.files.length > 1) || null }
    function toggle(key) { openPiles = openPiles.includes(key) ? openPiles.filter(k => k !== key) : openPiles.concat([key]) }
    function use(name) {                  // a click on a pile, or Return
        const heap = heaps[name]
        if (heap && heap.showing) opened([fileNamed(heap.showing)])
        else if (Piles.isMore(name)) wanted("show", (laid.rest[name] || []).map(fileNamed))
        else {
            toggle(name)
            if (openPiles.includes(name) && !laid.open[name]) { toggle(name); wanted("show", sectionNamed(name).files.map(fileNamed)) } // no room for a single one
        }
    }
    onStacksChanged: openPiles = []
    function pick(name, more) {
        if (more) chosen = chosen.includes(name) ? chosen.filter(n => n !== name) : chosen.concat([name])
        else chosen = [name]
        at = name
    }
    function rename(name) {
        const key = laid.inside[name]
        if (key && !openPiles.includes(key)) toggle(key)
        if (fileNamed(name) && !Ground.isDisk(name) && places[name]) { pick(name); naming = name }
    }
    function press(name, m, spot) {       // a hand on something: whether it takes one more, or this one alone
        const more = m.modifiers & (Qt.ControlModifier | Qt.ShiftModifier)
        forceActiveFocus()
        naming = ""
        if (more && m.button === Qt.LeftButton) pick(name, true); else if (!chosen.includes(name)) pick(name)
        at = name
        if (m.button === Qt.RightButton) {
            const s = chosen.length === 1 && !(heaps[name] && heaps[name].showing) ? sectionNamed(name) : null
            menuWanted(picked, spot.x, spot.y, s ? { key: s.key, name: s.name, open: laid.open[s.key] === true, fixed: kept[s.key] !== undefined, place: places[name] } : null)
        }
        return !!more
    }

    // ---- which of them there are ---------------------------------------------------------------
    ListModel { id: rows }
    ListModel { id: heads }
    property var heaps: ({})              // { key: Pile }
    function meet(key, heap) { const all = Object.assign({}, heaps); if (heap) all[key] = heap; else delete all[key]; heaps = all }
    property var known: ({})              // what was there the last time: { file: the pile it lay in, or "" }
    property bool filled: false
    onLaidChanged: Qt.callLater(fill)    // the places first
    onReadyChanged: Qt.callLater(fill)
    onWidthChanged: Qt.callLater(fill)
    onCarryingChanged: Qt.callLater(fill)
    function fill() {
        if (!ready || width <= 0 || height <= 0 || carrying) return // the end of a drag is told to the file it began with, so that one stays until then
        const listed = model => { const all = {}; for (let i = 0; i < model.count; ++i) all[model.get(i).name] = true; return all }
        for (let i = heads.count - 1; i >= 0; --i) if (piles.itemAt(i).faded) heads.remove(i)
        let have = listed(heads)
        for (const name of names) if (Piles.isPile(name) && !have[name]) heads.append({ name: name })
        // Of a closed pile only the cards that are seen are there, and those on their way to it.
        const there = {}
        for (const name of names) if (!Piles.isPile(name)) there[name] = true
        for (const key in heaps) for (const name of heaps[key].cards()) there[name] = true
        for (const name in landing) if (byName[name] && known[name] === undefined) there[name] = true
        for (let i = rows.count - 1; i >= 0; --i) { const name = rows.get(i).name; if (!byName[name] || !there[name] && !ones.itemAt(i).moving) rows.remove(i) }
        have = listed(rows)
        for (const name in there) if (!have[name]) rows.append({ name: name })
        const now = {}
        for (const f of files) now[f.name] = laid.inside[f.name] || ""
        known = now
        for (const name in landing) if (known[name] !== undefined) delete landing[name]
        filled = true
        const left = chosen.filter(n => places[n])
        if (left.length !== chosen.length) chosen = left
        if (naming && !places[naming]) naming = ""
        tell()
    }
    function tell() { if (filled && !ordered && !stacks && names.some(n => !kept[n] || kept[n].c !== places[n].c || kept[n].r !== places[n].r)) placed(places) }

    // ---- keys -----------------------------------------------------------------------------------
    property string typed: ""
    Timer { id: typing; interval: 900; onTriggered: ground.typed = "" }
    Keys.onPressed: e => {
        const command = e.modifiers & Qt.ControlModifier, shift = e.modifiers & Qt.ShiftModifier, some = picked
        const heap = chosen.length === 1 && heaps[chosen[0]] || null, turned = Object.values(heaps).find(h => h.showing)
        const arrow = { [Qt.Key_Left]: [-1, 0], [Qt.Key_Right]: [1, 0], [Qt.Key_Up]: [0, -1], [Qt.Key_Down]: [0, 1] }[e.key]
        e.accepted = true
        if (heap && (command ? e.key === Qt.Key_O || e.key === Qt.Key_Down : e.key === Qt.Key_Return || e.key === Qt.Key_Enter || e.key === Qt.Key_Space && !typed && !turned)) use(heap.name)
        else if (command && (e.key === Qt.Key_O || e.key === Qt.Key_Down)) { if (some.length) opened(some) }
        else if (command && e.key === Qt.Key_A) chosen = names.filter(n => !Piles.isMore(n))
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
        else if (e.key === Qt.Key_Space && !typed) { if (turned) wanted("look", [fileNamed(turned.showing)]); else if (some.length) wanted("look", some) }
        else if (e.key === Qt.Key_Escape && openPiles.length) { const last = openPiles[openPiles.length - 1]; toggle(last); pick(last) }
        else if (e.key === Qt.Key_Escape && chosen.length) chosen = []
        else if (e.text && e.text >= " " && e.key !== Qt.Key_Delete && e.key !== Qt.Key_Backspace) {
            typed += e.text.toLowerCase()
            typing.restart()
            const said = n => (sectionNamed(n) || { name: Piles.isPile(n) ? "" : Ground.shownAs(n) }).name
            const hit = names.slice().sort((a, b) => said(a).localeCompare(said(b))).find(n => said(n).toLowerCase().startsWith(typed))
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
            if (m.button === Qt.RightButton) ground.menuWanted([], m.x, m.y, null)
        }
        function menuHere(x, y) { ground.forceActiveFocus(); ground.naming = ""; ground.chosen = []; ground.menuWanted([], x, y, null) }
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
        onReleased: m => {                // it closes what is open, and only then it is one for Mission Control
            if (!frame.visible && m.button === Qt.LeftButton && !before.length) { if (ground.openPiles.length) ground.openPiles = []; else ground.emptied() }
            frame.visible = false
        }
        onCanceled: frame.visible = false
    }

    // ---- the files -----------------------------------------------------------------------------------
    property string under: ""             // the folder that would take what is carried
    Repeater { id: piles; model: heads; Pile { ground: ground } }
    Repeater {
        id: ones
        model: rows
        Item {
            id: one
            required property string name
            required property int index
            readonly property var file: ground.fileNamed(name)
            readonly property bool on: ground.chosen.includes(name)
            readonly property bool named: ground.naming === name
            readonly property bool moving: flight.moving

            // By itself, or in a pile and so deep below its top. From one to the other all of its looks go together.
            property string home: ""      // the key of the pile
            readonly property var heap: home ? ground.heaps[home] || null : null
            readonly property real lies: heap ? heap.deepOf(name) : NaN
            property real deep: 0
            onLiesChanged: if (!isNaN(lies)) deep = lies
            property var was: Piles.LOOSE
            property bool lands: false    // what comes into a pile from elsewhere comes from above, not from the side where the turned cards go
            readonly property var aim: home ? Piles.pose(lands ? Math.max(0, deep) : deep) : Piles.LOOSE
            readonly property bool held: heap !== null && heap.held
            onDeepChanged: if (deep >= 0) lands = false
            onHeldChanged: { if (lands && deep < 0) { was = pose; flight.go(cell.x, cell.y, ground.reach, true) } lands = false }
            readonly property var pose: flight.part < 1 ? Piles.between(was, aim, flight.part) : aim
            property point cell
            function fly() {
                const to = ground.laid.inside[name] || "", place = ground.laid.places[to || name]
                if (!place) return        // it is gone from the folder, and in a moment from here
                const p = Ground.at(ground.grid, place), anew = to !== home
                if (anew) { was = pose; home = to; lands = to !== "" && !held }
                cell = Qt.point(p.x, p.y)
                flight.go(p.x, p.y, ground.reachOf(), anew)
            }
            Connections { target: ground; function onLaidChanged() { one.fly() } }
            onMovingChanged: if (!moving && home) Qt.callLater(ground.fill)
            Component.onCompleted: {
                const from = ground.landing[name], before = ground.known[name], lay = before ? ground.heaps[before] : null
                home = ground.laid.inside[name] || ""
                fly()
                flight.put(cell.x, cell.y)
                if (!ground.filled) return // the first time all of them are where they are
                lands = false
                if (from) { was = Piles.LOOSE; lands = home !== "" && !held; flight.put(from.x, from.y); flight.go(cell.x, cell.y, Math.max(ground.reach, 130 + Math.hypot(cell.x - from.x, cell.y - from.y)), true) }
                else if (lay && !home) { deep = lay.deepOf(name); was = Piles.pose(deep); flight.put(lay.x, lay.y); flight.go(cell.x, cell.y, ground.reach, true) }
                else if (before === undefined && deep >= 0) { born.jump(0); born.goal = 1 }
            }

            width: Ground.WIDE
            height: Ground.HIGH
            x: flight.x
            y: flight.y
            z: named ? 3 : home || moving ? 1 + 1 / (2 + Math.max(-1, deep)) : on ? 1 : 0 // the upper cards of a pile over the lower ones
            opacity: pose.seen * (ground.carrying && (home ? ground.chosen.includes(home) && (!heap || !heap.showing || heap.showing === name) : on) ? 0.35 : 1)
            visible: opacity > 0
            scale: born.value * (1 + grows.value)
            transformOrigin: Item.Center
            Flight { id: flight }
            Body { id: born; size: 90; material: Newton.GEL; fine: 0.002; goal: 1 }
            Body { id: grows; size: 70; material: Newton.RUBBER; fine: 0.001; goal: ground.under === one.name ? 0.09 : 0 }

            Accessible.role: Accessible.ListItem
            Accessible.name: Ground.shownAs(name)
            Accessible.selected: on
            Accessible.ignored: home !== ""

            Rectangle {
                x: (parent.width - width) / 2
                y: 2
                width: Ground.ICON + 10
                height: width
                visible: one.on || ground.under === one.name
                radius: Corner.free(width)
                color: words.dark ? Qt.rgba(0, 0, 0, 0.16) : Qt.rgba(1, 1, 1, 0.22)
            }
            FilePicture { id: face; x: (parent.width - width) / 2 + one.pose.x; y: 7; size: Ground.ICON; rotation: one.pose.turn; look: ground.look; file: one.file }
            Label { id: words; ground: ground; text: Ground.shownAs(one.name); on: one.on; spot: one.cell; opacity: Math.max(0, 4 * one.pose.words - 3); visible: opacity > 0 && !one.named }

            MouseArea {
                id: hand
                property bool alone: false     // it was the only one before this press
                property bool more: false
                x: 14
                y: 0
                width: parent.width - 28
                height: words.y + words.high + 4
                enabled: ground.awake && !one.named && !one.home
                acceptedButtons: Qt.LeftButton | Qt.RightButton
                onPressed: m => {
                    slow.stop()
                    alone = ground.chosen.length === 1 && one.on
                    bundle.from = mapToItem(ground, m.x, m.y)
                    more = ground.press(one.name, m, bundle.from)
                }
                function menuHere(x, y) { slow.stop(); ground.press(one.name, { button: Qt.RightButton, modifiers: 0 }, mapToItem(ground, x, y)) }
                onClicked: m => {
                    if (m.button !== Qt.LeftButton || more) return
                    if (alone && m.y > words.y - hand.y) slow.restart(); else ground.chosen = [one.name]
                }
                onDoubleClicked: m => { slow.stop(); if (m.button === Qt.LeftButton) ground.opened(ground.picked) }
                Timer { id: slow; interval: Qt.styleHints.mouseDoubleClickInterval + 100; onTriggered: if (one.on && !hand.drag.active) ground.rename(one.name) }
                drag.target: bundle
                drag.threshold: 6
                Bundle { id: bundle; ground: ground; files: ground.picked.length ? ground.picked : one.file ? [one.file] : []; Drag.active: hand.drag.active; onBegun: slow.stop() }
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
    // What was dropped comes into the folder a moment later, and then goes from the hand to its place: { name: where it was let go }.
    property var landing: ({})
    function land(urls, x, y) {
        const now = Date.now(), next = {}
        for (const n in landing) if (now - landing[n].at < 10000) next[n] = landing[n]
        for (const u of urls) { let name = u.replace(/\/+$/, "").replace(/^.*\//, ""); try { name = decodeURIComponent(name) } catch (e) {} next[name] = { x: x - Ground.WIDE / 2, y: y - 7 - Ground.ICON / 2, at: now } }
        landing = next
    }
    function folderAt(x, y) {
        return names.find(n => { const p = Ground.at(grid, places[n]), f = fileNamed(n); return f && f.folder && !(carrying && chosen.includes(n)) && x > p.x + 14 && x < p.x + Ground.WIDE - 14 && y > p.y && y < p.y + Ground.HIGH - 10 }) || ""
    }
    function drop(x, y, urls) {
        const into = folderAt(x, y)
        under = ""
        if (into) dropped(urls, fileNamed(into).path)
        else if (carrying && stacks) {    // a pile stays where it is put; a file goes back to its pile
            const now = Piles.pin(chosen.filter(n => !heaps[n] || !heaps[n].showing), laid.heads, places, ordered ? pins : kept, grid, x - carriedFrom.x, y - carriedFrom.y)
            if (Object.keys(now).length) pinned(now)
        }
        else if (carrying) carried(Ground.carry(chosen, places, grid, x - carriedFrom.x, y - carriedFrom.y))
        else { land(urls, x, y); dropped(urls, "") }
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
