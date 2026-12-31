pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner
import "../vault" as Vault

// The time zone, by the name of a city or a country. While somebody types, the places that fit stand above the field: below it is
// the end of the window. The arrows choose, Return or a click takes one, and leaving the field keeps what was there.
Vault.Field {
    id: field
    required property var setup
    property string zone: ""              // "Asia/Jakarta"
    property string name: ""              // "Jakarta, GMT+7"
    property int at: 0
    property bool open: false
    readonly property var found: open ? setup.zonesFor(input.text === name ? "" : input.text, 400) : []
    signal picked(string id)

    label: "Time zone"
    text: name
    z: 2

    function show() { if (!open) { open = true; at = Math.max(0, found.findIndex(z => z.id === zone)); list.positionViewAtIndex(at, ListView.Center) } }
    function take(index) {
        const z = found[index]
        open = false
        if (z) picked(z.id)
        input.text = Qt.binding(() => field.name)
        input.selectAll()
    }
    function step(by) { if (open) { at = Math.max(0, Math.min(found.length - 1, at + by)); list.positionViewAtIndex(at, ListView.Contain) } else show() }

    input.onActiveFocusChanged: if (input.activeFocus) input.selectAll(); else if (open) take(-1)
    input.onTextEdited: { show(); at = 0; list.positionViewAtBeginning() }
    // The page turns with Return; while places are shown it only takes one.
    input.Keys.onReturnPressed: e => { if (open) take(at); else e.accepted = false }
    input.Keys.onEnterPressed: e => { if (open) take(at); else e.accepted = false }
    input.Keys.onEscapePressed: e => { if (open) take(-1); else e.accepted = false }
    input.Keys.onUpPressed: step(-1)
    input.Keys.onDownPressed: step(1)
    TapHandler { onTapped: { field.input.forceActiveFocus(); field.show() } }

    Rectangle {
        visible: field.open
        x: field.lead
        y: -height - 6
        width: field.width - field.lead
        height: Math.max(1, Math.min(6, field.found.length)) * 28 + 8
        radius: 12
        color: field.look.dark ? "#2c2c2e" : "#ffffff"
        border { width: 1; color: field.look.line }
        Text { anchors.centerIn: parent; visible: !field.found.length; text: "No such place"; color: field.look.quiet; font { family: field.look.font; pixelSize: 13 } }
        ListView {
            id: list
            anchors { fill: parent; margins: 4 }
            clip: true
            model: field.found
            boundsBehavior: Flickable.StopAtBounds
            delegate: Rectangle {
                id: row
                required property var modelData
                required property int index
                readonly property bool chosen: index === field.at
                width: list.width
                height: 28
                radius: Corner.inside(12, 4)
                color: chosen ? field.look.accent : "transparent"
                Accessible.role: Accessible.ListItem
                Accessible.name: modelData.city + ", " + modelData.country + ", " + modelData.offset
                Text {
                    anchors { left: parent.left; leftMargin: 10; right: gmt.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: row.modelData.city + (row.modelData.country && row.modelData.country !== row.modelData.city ? ", " + row.modelData.country : "")
                    color: row.chosen ? "#ffffff" : field.look.text
                    font { family: field.look.font; pixelSize: 13 }
                }
                Text { id: gmt; anchors { right: parent.right; rightMargin: 10; verticalCenter: parent.verticalCenter } text: row.modelData.offset; color: row.chosen ? "#ffffff" : field.look.quiet; font { family: field.look.font; pixelSize: 12; features: ({ "tnum": 1 }) } }
                HoverHandler { onHoveredChanged: if (hovered) field.at = row.index }
                TapHandler { onTapped: field.take(row.index) }
            }
        }
        Scroller { anchors.fill: list; view: list }
    }
}
