pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"

// What is in a tab: one pane, or two beside each other to carry files between them.
Item {
    id: page
    required property var look
    required property var space
    property string start: ""
    property var options: ({})
    property bool split: false
    property bool second: false           // the right one has the keys
    readonly property var pane: split && second && other.item ? other.item : first
    readonly property real half: Math.round(width / 2)

    // What there is to come back to after a restart. A search is over then: the folder it began in.
    function held() { return (split && other.item ? [first, other.item] : [first]).map(p => p.location.startsWith("search:") ? p.back[p.back.length - 1] || "" : p.location) }
    function part(location) { split = true; other.item.go(location) }

    function pick() { if (visible && pane) pane.forceActiveFocus() }
    onPaneChanged: pick()
    onVisibleChanged: pick()
    function target(x, y) { return split && x >= half ? other.item.target(x - half, y) : first.target(x, y) }

    component Pane: FolderView {
        id: one
        look: page.look
        vault: page.space.vault
        hand: page.space.hand
        above: page.space.above + (page.split ? 24 : 0)
        options: page.options
        onOpened: (entries, apart) => page.space.open(entries, apart)
        onMenu: (i, x, y) => page.space.onMenu(i, x, y)
        onHeadMenu: (x, y) => page.space.onHeadMenu(x, y)
        onNamed: (path, name) => page.space.rename(path, name)
        onChangedOptions: change => page.space.change(change)
        Connections { target: one.list; function onChanged() { page?.space?.touch() } function onPicksChanged() { page?.space?.touch() } }   // the list outlives a window that closes
        onLocationChanged: { const own = page.space.viewOf(location); if (own) options = own }
        Component.onCompleted: go(page.start)
    }
    Pane { id: first; focus: true; height: parent.height; width: page.split ? page.half : parent.width; active: page.pane === first; onLooked: page.second = false }
    Loader { id: other; active: page.split; x: page.half; width: page.width - page.half; height: parent.height; sourceComponent: Pane { active: page.pane === this; onLooked: page.second = true } }
    component Name: Text {                // with two panes the title of the window is not enough
        property var of: null
        visible: page.split && of !== null
        y: page.space.above + 4
        width: page.half
        horizontalAlignment: Text.AlignHCenter
        textFormat: Text.PlainText
        text: of && of.list ? of.list.title : ""
        color: page.pane === of ? page.look.text : page.look.quiet
        font { family: page.look.font; pixelSize: 12; weight: page.pane === of ? Font.DemiBold : Font.Normal }
    }
    Name { of: first }
    Name { x: page.half; of: other.item }
    Rectangle { visible: page.split; x: page.half - 1; width: 1; height: parent.height; color: page.look.line }
}
