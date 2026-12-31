pragma ComponentBehavior: Bound
import QtQuick
import "../kit"
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner

// Apps: all that is installed on one pane of glass. Typing finds, by name and by what an app is for. The icons come up from
// the Dock and settle, each on its own spring, the far ones last.
Item {
    id: view
    required property var look
    property var apps: []                 // [{ id, name, source, plate, about: "words to find it by", kind: "Office;…", late: true }]
    property string kind: ""
    property int current: -1
    property int wave: 0                  // counts how often it was opened
    readonly property alias pane: pane
    readonly property alias search: search.input
    signal chosen(string id)
    signal menuWanted(string id, real x, real y)
    signal cancelled()

    readonly property var kinds: [["", "All"], ["Office", "Work"], ["Graphics", "Create"], ["Network", "Internet"], ["AudioVideo", "Media"], ["Game", "Games"], ["Development", "Develop"], ["System|Settings|Utility", "Tools"]]
    readonly property var used: kinds.filter(k => !k[0] || apps.some(a => fits(a, k[0])))
    function fits(app, kind) { return kind.split("|").some(k => (";" + app.kind + ";").includes(";" + k + ";")) }

    readonly property string words: search.text.trim().toLowerCase()
    readonly property var found: {
        if (!words) return apps.filter(a => !kind || fits(a, kind))
        // Best first: the name begins with it, a word in the name does, it is somewhere in the name, it is what the app is for.
        const rank = a => { const n = a.name.toLowerCase(), at = n.indexOf(words)
            return at === 0 ? 0 : at > 0 && !/[a-z0-9]/.test(n[at - 1]) ? 1 : at > 0 ? 2 : (" " + a.about.toLowerCase()).includes(" " + words) ? 3 : 9 }
        return apps.map(a => ({ a: a, r: rank(a) })).filter(e => e.r < 9).sort((x, y) => x.r - y.r).map(e => e.a)
    }
    onFoundChanged: { current = words && found.length ? 0 : -1; grid.contentY = grid.originY }

    readonly property int columns: Math.max(1, Math.floor(grid.width / 104))
    function move(by) {
        if (!found.length) return
        current = current < 0 ? 0 : Math.max(0, Math.min(found.length - 1, current + by))
        const top = Math.floor(current / columns) * grid.cellHeight
        if (top < roller.at) roller.glideTo(top)
        else if (top + grid.cellHeight > roller.at + grid.height) roller.glideTo(top + grid.cellHeight - grid.height)
    }
    function opened() { search.text = ""; kind = ""; current = -1; wave++; search.input.forceActiveFocus() }

    implicitWidth: 788
    implicitHeight: 560
    Pane { id: pane; anchors.fill: parent; look: view.look; radius: Corner.around(search.height / 2, 18) }

    SearchField {
        id: search
        x: 18
        y: 18
        width: parent.width - 36
        height: 40
        look: view.look.ground ? view.look : flat
        hint: "Search Apps"
        onSubmitted: { const a = view.found[Math.max(0, view.current)]; if (a) view.chosen(a.id) }
        onCancelled: view.cancelled()
        input.font.pixelSize: 16
        Keys.onPressed: e => {
            const by = { [Qt.Key_Left]: -1, [Qt.Key_Right]: 1, [Qt.Key_Up]: -view.columns, [Qt.Key_Down]: view.columns }[e.key]
            if (by === undefined || Math.abs(by) === 1 && view.current < 0) return
            e.accepted = true
            view.move(by)
        }
    }
    Look { id: flat; dark: view.look.dark; accent: view.look.accent; solid: true } // the pane has the glass already

    Row {
        id: chips
        x: 18
        y: search.y + search.height + 12
        spacing: 6
        opacity: view.words ? 0.35 : 1
        Repeater {
            model: view.used
            Rectangle {
                id: chip
                required property var modelData
                readonly property bool on: view.kind === modelData[0] && !view.words
                width: label.implicitWidth + 24
                height: 26
                radius: Corner.capsule(height)
                color: on ? view.look.accent : hover.hovered ? view.look.hover : "transparent"
                Text { id: label; anchors.centerIn: parent; text: chip.modelData[1]; color: chip.on ? "#ffffff" : view.look.text; font { family: view.look.font; pixelSize: 13; weight: Font.Medium } }
                HoverHandler { id: hover }
                TapHandler { onTapped: { search.text = ""; view.kind = chip.modelData[0]; view.wave++ } }
            }
        }
    }

    GridView {
        id: grid
        x: 18
        y: chips.y + chips.height + 12
        width: parent.width - 36
        height: parent.height - y - 14
        clip: true
        cellWidth: width / view.columns
        cellHeight: 112
        model: view.found
        cacheBuffer: 224
        delegate: Item {
            id: cell
            required property var modelData
            required property int index
            readonly property bool lit: index === view.current
            readonly property int far: Math.floor(index / view.columns) + Math.abs(index % view.columns - (view.columns - 1) / 2)
            width: grid.cellWidth
            height: grid.cellHeight
            readonly property int wave: view.wave
            onWaveChanged: rise()
            Component.onCompleted: rise()
            function rise() { fall.jump(26 + 22 * far); fall.goal = 0 }

            Rectangle { anchors { fill: parent; margins: 3 } radius: Corner.free(height); color: view.look.hover; visible: cell.lit || over.hovered }
            Column {
                anchors.horizontalCenter: parent.horizontalCenter
                y: 12 + fall.value
                spacing: 6
                AppIcon {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: 64
                    height: 64
                    scale: 1 - Math.min(0.12, press.pressed ? 0.12 : 0)
                    Behavior on scale { NumberAnimation { duration: 90 } }
                    source: cell.modelData.source
                    plate: cell.modelData.plate
                    dark: view.look.dark
                }
                Text {
                    width: grid.cellWidth - 14
                    horizontalAlignment: Text.AlignHCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: cell.modelData.name
                    color: view.look.text
                    font { family: view.look.font; pixelSize: 12 }
                }
            }
            Body { id: fall; size: 90; material: Newton.GEL }
            HoverHandler { id: over }
            TapHandler { id: press; acceptedButtons: Qt.LeftButton; onTapped: view.chosen(cell.modelData.id) }
            TapHandler { acceptedButtons: Qt.RightButton; onTapped: at => { const p = cell.mapToItem(null, at.position.x, at.position.y); view.menuWanted(cell.modelData.id, p.x, p.y) } }
        }
    }
    Scroller { id: roller; anchors.fill: grid; view: grid }
    Text {
        anchors.centerIn: grid
        visible: !view.found.length
        text: view.words ? "No app for “" + search.text.trim() + "”" : "Nothing here"
        textFormat: Text.PlainText
        color: view.look.quiet
        font { family: view.look.font; pixelSize: 15 }
    }
}
