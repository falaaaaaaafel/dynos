import QtQuick
import "../shell/kit"
import "../shell/look"

// Everything that goes on out of sight, in the middle of its way: a page under the bar of its window, a sidebar, a strip, a menu. Light and dark.
Item {
    id: scene
    implicitWidth: 1240
    implicitHeight: 470
    property bool set: false
    readonly property var mails: [["Ada Lovelace", "The engine weaves algebraic patterns", "just as the loom weaves flowers and leaves"], ["Isaac Newton", "Notes on the prism", "The rays differ in colour, and each keeps its own angle"], ["Marie Curie", "Samples for Thursday", "Eight tonnes went in, a tenth of a gram came out"],
        ["Emmy Noether", "Symmetry and what stays", "For every symmetry there is a quantity that is kept"], ["Lise Meitner", "Walk in the snow", "We sat down on a tree and began to calculate"], ["Michael Faraday", "Lines of force", "Iron filings, paper, and a very good magnet"], ["Chien-Shiung Wu", "Cobalt at low temperature", "The mirror does not show the same world"]]
    component Side: Rectangle {
        id: side
        property bool dark: false
        property alias roller: roller
        property alias strip: strip
        property alias most: most
        property alias names: names
        width: 620; height: 470
        color: dark ? "#101a30" : "#a9c8f2"
        Look { id: theme; dark: side.dark }
        AppFrame {
            id: frame
            x: 20; y: 20; width: 580; height: 430
            look: theme
            title: "Letters"
            subtitle: "128 messages"
            tools: [GlassButton { look: frame.barLook; text: "Reply"; glyph: "pencil" }]
            sidebar: Item {
                width: parent.width; height: 360
                ListView {
                    id: names
                    anchors.fill: parent; clip: true
                    model: ["Inbox", "Drafts", "Sent", "Archive", "Prism", "Orbits", "Tides", "Lenses", "Cooling", "Alchemy", "The Mint", "Cambridge", "Royal Society", "Woolsthorpe", "Trinity"]
                    delegate: SideRow { required property string modelData; width: names.width; look: theme; glyph: "folder"; text: modelData; chosen: modelData === "Lenses" }
                }
                Scroller { id: most; anchors.fill: names; view: names }
            }
            ListView {
                id: list
                anchors { fill: parent; bottomMargin: 44 }
                topMargin: frame.barHeight; clip: true
                model: 40
                delegate: Item {
                    required property int index
                    readonly property var mail: scene.mails[index % scene.mails.length]
                    width: ListView.view.width; height: 58
                    Rectangle { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 14 } height: 1; color: theme.line }
                    Column {
                        x: 14; anchors.verticalCenter: parent.verticalCenter; spacing: 1
                        Text { text: mail[0]; color: theme.text; font { family: theme.font; pixelSize: 13; weight: Font.DemiBold } }
                        Text { text: mail[1]; color: theme.text; font { family: theme.font; pixelSize: 12 } }
                        Text { text: mail[2]; color: theme.quiet; font { family: theme.font; pixelSize: 12 } }
                    }
                }
            }
            Scroller { id: roller; anchors.fill: list; view: list }
            ListView {
                id: tags
                anchors { left: parent.left; right: parent.right; bottom: parent.bottom; leftMargin: 10; rightMargin: 10 }
                height: 36
                orientation: ListView.Horizontal
                spacing: 6
                clip: true
                model: ["Optics", "Motion", "Gravity", "Calculus", "Heat", "Sound", "Tides", "Comets", "Colours"]
                delegate: Rectangle { required property string modelData; width: word.width + 24; height: 26; radius: 13; color: theme.hover; Text { id: word; anchors.centerIn: parent; text: modelData; color: theme.text; font { family: theme.font; pixelSize: 12 } } }
            }
            Scroller { id: strip; anchors.fill: tags; view: tags; sideways: true }
        }
    }
    Side { id: light }
    Side { id: dark; x: 620; dark: true }
    function at(t) {
        if (set || t < 0.2) return
        set = true
        for (const s of [light, dark]) { s.roller.put(262); s.strip.put(70); s.most.put(60) }
    }
}
