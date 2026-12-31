import QtQuick
import "../shell/kit"
import "../shell/look"
import "../shell/physics/Newton.js" as Newton

// A menu at twelve moments: how it opens, one picture of the screen after another, and in the last row how it goes. The red dot is
// where it was clicked. Then as it is used, with a submenu, and above the Dock.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 860
    property bool live: false
    function at(t) { if (t > 0.8 && !live) { live = true; used.open = true; above.open = true } if (t > 1.3 && used.settled && !used.sub) { used.current = 3; used.unfold() } }
    Image { id: desk; anchors.fill: parent; source: "../wallpapers/newton-prism-light.jpg"; fillMode: Image.PreserveAspectCrop }
    GlassGround { id: backdrop; of: desk }
    Look { id: theme; ground: backdrop }
    readonly property var items: [{ label: "New Folder", key: "⇧⌘N", glyph: "folder" }, { label: "Get Info", key: "⌘I", glyph: "info" }, { line: true },
        { label: "Sort By", items: [{ label: "Name", checked: true }, { label: "Date" }, { label: "Size" }] }, { label: "Clean Up" }, { line: true }, { label: "Change Wallpaper…" }, { label: "Show View Options", key: "⌘J" }]
    Grid {
        x: 40; y: 30; columns: 6
        visible: !scene.live
        Repeater {
            model: 18
            Item {
                id: cell
                required property int index
                width: 205; height: 270
                readonly property bool going: index > 11
                readonly property real t: (going ? index - 12 : index) / 60
                Text { x: 0; y: -14; text: (cell.going ? "closing " : "opening ") + Math.round(1000 * cell.t) + " ms"; font.pixelSize: 11; color: "#333" }
                MenuSheet {
                    id: sheet
                    look: theme; items: scene.items; width: implicitWidth; height: implicitHeight; from: Qt.point(0, 0)
                    Component.onCompleted: {
                        layOut(); open = true; if (cell.going) open = false
                        const spring = Newton.springOf(morph.way.size, morph.way.material), first = cell.going ? 1 : 0.08 - 1, x = first === 1 ? 1 : first
                        const p = Newton.springAt(spring, x, 0, cell.t).x + (cell.going ? 0 : 1)
                        open = !cell.going || p > 0.01; morph.way.jump(p)
                    }
                }
                Rectangle { x: -2; y: -2; width: 4; height: 4; radius: 2; color: "red" }
            }
        }
    }
    MenuSheet { id: used; look: theme; items: scene.items; x: 120; y: 80; width: implicitWidth; height: implicitHeight; from: Qt.point(0, 0) }
    MenuSheet { id: above; look: theme; items: scene.items.slice(3); upwards: true; x: 700 - width / 2; y: 420 - height; width: implicitWidth; height: implicitHeight; from: Qt.point(width / 2, height) }
}
