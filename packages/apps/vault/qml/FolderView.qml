pragma ComponentBehavior: Bound
import QtQuick

// One pane: a folder (or the Trash, or what was found) in one of four views, and the way the user came here.
FocusScope {
    id: pane
    required property var look
    required property var vault
    required property var hand
    property var options: ({})           // { view, size, sort, backwards, grouping, foldersFirst, hidden, columns: [{ id, width }] }
    property bool active: true
    property real above: 0
    property string location: ""
    property var back: []                // where Back leads, the last one first
    property var ahead: []
    readonly property string view: options.view || "icons"
    readonly property var face: loader.item
    readonly property var list: view === "columns" && face && face.list ? face.list : main
    readonly property var board: face ? face.board : null
    readonly property var main: vault.listing()
    readonly property bool trash: location === "trash:"
    signal opened(var entries, bool apart)
    signal menu(int index, real x, real y)
    signal headMenu(real x, real y)
    signal named(string path, string name)
    signal looked()
    signal changedOptions(var change)    // by the headings of the list

    function go(to, keep) {              // keep: not a step of its own, as when Back leads there
        if (!to || to === location) return
        if (!keep && location) { back = [location].concat(back).slice(0, 100); ahead = [] }
        location = to
    }
    function goBack() { if (!back.length) return; const to = back[0]; ahead = [location].concat(ahead); back = back.slice(1); go(to, true) }
    function goAhead() { if (!ahead.length) return; const to = ahead[0]; back = [location].concat(back); ahead = ahead.slice(1); go(to, true) }
    function goUp() {                    // to the folder around this one, which stays chosen there
        if (!location.startsWith("/") || location === "/") return
        const from = location, way = vault.way(from)
        go(way[way.length - 2].path)
        list.pickPaths([from])
    }
    function open(i, apart) { const e = list.get(i); if (e.path) opened(list.isPicked(i) && !apart ? list.chosen() : [e], apart === true) }
    function rename() { if (board) board.rename() }
    function target(x, y) { const p = mapToItem(loader, x, y); return face ? face.target(p.x, p.y) : null }

    // Whatever moved the listing, for example a folder that is gone, is where the pane is.
    onLocationChanged: if (view !== "columns") main.location = location
    onViewChanged: if (view !== "columns") main.location = location
    Connections { target: pane.main; function onLocationChanged() { if (pane.view !== "columns" && pane.main.location) pane.location = pane.main.location } }

    Binding { target: pane.main; property: "sort"; value: pane.options.sort || "name" }
    Binding { target: pane.main; property: "backwards"; value: pane.options.backwards === true }
    Binding { target: pane.main; property: "grouping"; value: pane.options.grouping || "" }
    Binding { target: pane.main; property: "foldersFirst"; value: pane.options.foldersFirst !== false }
    Binding { target: pane.main; property: "hidden"; value: pane.options.hidden === true }

    Loader {
        id: loader
        anchors.fill: parent
        focus: true
        sourceComponent: ({ icons: icons, list: lines, columns: columns, gallery: gallery })[pane.view]
    }

    Component {
        id: icons
        Board {
            id: field
            readonly property var board: field
            focus: true
            look: pane.look
            list: pane.main
            hand: pane.hand
            active: pane.active
            size: pane.options.size || 64
            above: pane.above
            home: pane.vault.home
            cut: pane.vault.cut
            face: IconCell {}
            onOpened: (i, apart) => pane.open(i, apart)
            onMenu: (i, x, y) => pane.menu(i, x, y)
            onNamed: (path, name) => pane.named(path, name)
            onLooked: pane.looked()
        }
    }
    Component {
        id: lines
        FocusScope {
            id: sheet
            focus: true
            readonly property alias board: field
            // As many columns as leave the name enough room; the last ones go first.
            readonly property var shown: { let room = width - 200; return (pane.main.folder ? [] : [{ id: "where", width: 150 }]).concat(pane.options.columns || []).filter(c => (room -= c.width) >= 0) }
            function target(x, y) { return field.target(x, y) }
            Board {
                id: field
                anchors.fill: parent
                focus: true
                look: pane.look
                list: pane.main
                hand: pane.hand
                active: pane.active
                lines: true
                size: 18
                above: heads.y + heads.height
                home: pane.vault.home
                cut: pane.vault.cut
                face: LineCell { columns: sheet.shown; unfolds: pane.main.folder !== "" }
                onOpened: (i, apart) => pane.open(i, apart)
                onMenu: (i, x, y) => pane.menu(i, x, y)
                onNamed: (path, name) => pane.named(path, name)
                onLooked: pane.looked()
            }
            Heads {
                id: heads
                y: pane.above
                width: parent.width
                look: pane.look
                columns: sheet.shown
                sort: pane.options.sort || "name"
                backwards: pane.options.backwards === true
                onSorted: by => pane.changedOptions(by === sort ? { backwards: !backwards } : { sort: by, backwards: false })
                onWide: (id, w) => pane.changedOptions({ columns: pane.options.columns.map(c => c.id === id ? { id: id, width: w } : c) })
                onMenu: (x, y) => pane.headMenu(x, y)
            }
        }
    }
    Component { id: columns; Columns { focus: true; pane: pane } }
    Component { id: gallery; Gallery { focus: true; pane: pane } }

    Column {                              // nothing to see, and why
        anchors { centerIn: parent; verticalCenterOffset: pane.above / 2 }
        visible: pane.list !== null && pane.list.count === 0 && pane.view !== "columns" && (!pane.list.busy || slow.over)
        spacing: 6
        width: Math.min(320, parent.width - 40)
        Text {
            width: parent.width
            horizontalAlignment: Text.AlignHCenter
            wrapMode: Text.Wrap
            textFormat: Text.PlainText
            text: pane.list.error || (pane.list.busy ? "Searching" : pane.trash ? "The Trash is empty" : pane.location.startsWith("/") ? "Empty folder" : pane.location === "recent:" ? "No recent files" : "Nothing found")
            color: pane.look.quiet
            font { family: pane.look.font; pixelSize: 15; weight: Font.Medium }
        }
    }
    Timer { id: slow; property bool over: false; interval: 400; running: pane.list !== null && pane.list.busy; onTriggered: over = true; onRunningChanged: if (running) over = false }
}
