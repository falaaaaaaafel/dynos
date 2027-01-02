pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../look/Corner.js" as Corner

// The settings of an app in a window of their own, as large as they are: the parts as a row of pictures on top, and below what
// belongs to the one that is chosen: the app puts its rows there and shows those of `part`. Vault has one.
AppWindow {
    id: window
    property var parts: []
    property string part: parts.length ? parts[0].id : ""
    default property alias pages: page.data
    readonly property alias popup: layer
    keeps: ""
    heading: ""
    frame.sideShown: false
    frame.bare: true
    glass: false                          // it lies over the window of its app, whose words would be seen through it
    frame.sheets: layer.there
    width: 460
    height: 480
    minimumWidth: width
    maximumWidth: width
    minimumHeight: height
    maximumHeight: height
    Component.onCompleted: desk.offer(window, () => JSON.stringify([{ title: "File", items: [{ id: "close", label: "Close", key: "⌘W" }] }, { title: "View", items: parts.map(p => ({ id: p.id, label: p.label, checked: p.id === part })) }]), id => { if (id === "close") window.close(); else window.part = id })

    FocusScope {
        id: keys
        anchors.fill: parent
        focus: true
        Keys.onPressed: e => {
            if (e.key !== Qt.Key_Escape && !((e.key === Qt.Key_W || e.key === Qt.Key_Comma) && e.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) return
            e.accepted = true
            if (layer.open) layer.end(); else window.close()
        }
        Text {
            parent: window.frame          // over the bar
            anchors.horizontalCenter: parent.horizontalCenter
            y: (window.frame.barHeight - height) / 2
            text: window.title
            color: window.look.text
            opacity: window.active ? 1 : 0.5
            font { family: window.look.font; pixelSize: 13; weight: Font.DemiBold }
        }
        Row {
            id: tabs
            anchors.horizontalCenter: parent.horizontalCenter
            y: window.frame.barHeight
            spacing: 4
            Repeater {
                model: window.parts
                Rectangle {
                    id: tab
                    required property var modelData
                    readonly property bool chosen: window.part === modelData.id
                    width: Math.max(68, name.implicitWidth + 2 * Corner.RIM)
                    height: 52
                    radius: Corner.free(height)
                    color: chosen ? (window.look.dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.06)) : over.hovered ? window.look.hover : "transparent"
                    activeFocusOnTab: true
                    Accessible.role: Accessible.PageTab
                    Accessible.name: modelData.label
                    Keys.onSpacePressed: window.part = modelData.id
                    Glyph { anchors.horizontalCenter: parent.horizontalCenter; y: 8; name: tab.modelData.glyph; size: 20; line: 1.8; color: tab.chosen ? window.look.accent : window.look.quiet }
                    Text { id: name; anchors.horizontalCenter: parent.horizontalCenter; y: 32; text: tab.modelData.label; color: tab.chosen ? window.look.accent : window.look.quiet; font { family: window.look.font; pixelSize: 11; weight: Font.Medium } }
                    HoverHandler { id: over }
                    TapHandler { onTapped: window.part = tab.modelData.id }
                }
            }
        }
        Rectangle { y: tabs.y + tabs.height + Corner.RIM; width: parent.width; height: 1; color: window.look.line }
        Flickable {
            id: view
            anchors { fill: parent; topMargin: tabs.y + tabs.height + Corner.RIM + 1 }
            contentHeight: page.height + 2 * Corner.PAD
            clip: true
            boundsBehavior: Flickable.StopAtBounds
            Column { id: page; x: Corner.SIDE + 8; y: Corner.PAD; width: view.width - 2 * x }
        }
        Scroller { anchors.fill: view; view: view }
        MenuLayer { id: layer; parent: window.frame; anchors.fill: parent; look: window.frame.sheetLook; onEnded: keys.forceActiveFocus() }
    }
}
