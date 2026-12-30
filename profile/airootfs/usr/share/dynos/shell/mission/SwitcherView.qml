pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner

// ⌘Tab: the open apps in a row, the last used first. The light slides on a spring and the icon it reaches is pushed.
Item {
    id: switcher
    required property var look
    property var apps: []                 // [{ id, name, source, plate, windows }]
    property int current: 0
    property real most: 1200
    readonly property real side: Math.max(44, Math.min(104, (most - 48) / Math.max(1, apps.length)))
    readonly property alias pane: pane
    signal chosen(int index)

    implicitWidth: apps.length * side + 28
    implicitHeight: side + 52

    function step(way) { if (apps.length) current = (current + way + apps.length) % apps.length }

    Pane { id: pane; anchors.fill: parent; look: switcher.look; contrast: 4.5; radius: Corner.around(light.radius, 14) }
    Rectangle {
        id: light
        x: 14 + slide.value
        y: 14
        width: switcher.side
        height: switcher.side
        radius: Corner.free(switcher.side)
        color: switcher.look.hover
        Body { id: slide; size: switcher.side; material: Newton.GEL; goal: switcher.current * switcher.side }
    }
    Repeater {
        model: switcher.apps
        Item {
            id: one
            required property var modelData
            required property int index
            readonly property bool lit: index === switcher.current
            x: 14 + index * switcher.side
            y: 14
            width: switcher.side
            height: switcher.side
            onLitChanged: if (lit) push.kick(slide.speed > 0 ? 60 : -60)
            Body { id: push; size: 60; material: Newton.RUBBER }
            AppIcon { anchors { fill: parent; margins: 6 } transform: Translate { x: push.value } source: one.modelData.source; plate: one.modelData.plate; dark: switcher.look.dark; sharp: 192 }
            HoverHandler { onPointChanged: if (hovered && point.velocity.x !== 0) switcher.current = one.index }
            TapHandler { onTapped: switcher.chosen(one.index) }
        }
    }
    Text {
        readonly property var app: switcher.apps[switcher.current] || null
        anchors { bottom: parent.bottom; bottomMargin: 12 }
        x: Math.max(14, Math.min(parent.width - width - 14, 14 + slide.value + switcher.side / 2 - width / 2))
        text: app ? app.name : ""
        color: switcher.look.text
        font { family: switcher.look.font; pixelSize: 14; weight: Font.Medium }
    }
}
