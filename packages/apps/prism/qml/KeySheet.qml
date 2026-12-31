pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"

// Every shortcut, from the same menus that act on them.
Sheet {
    id: sheet
    property var menus: []
    wide: 640
    title: "Keyboard Shortcuts"
    buttons: [{ id: "", label: "Done", accent: true }]
    onPressed: open = false
    onCancelled: open = false
    readonly property var more: [{ title: "Mouse and Keyboard", items: [{ label: "Hand Tool (Hold)", key: "Space" }, { label: "Next Page", key: "Space" }, { label: "Magnifier", key: "`" }, { label: "Deselect, Then Close the Tool", key: "Esc" }, { label: "Zoom at the Pointer", key: "⌘ scroll" }, { label: "Constrain Lines and Shapes", key: "⇧" }, { label: "Duplicate While Dragging", key: "⌥" }, { label: "Ignore Guides While Dragging", key: "⌘" }, { label: "Select Several", key: "⇧ click" }, { label: "Move the Selection", key: "← ↑ → ↓" }, { label: "Apply Crop", key: "↩" }] }]
    Flickable {
        id: view
        width: parent.width
        height: Math.min(grid.height, sheet.height - 160)
        contentHeight: grid.height
        clip: true
        Flow {
            id: grid
            width: view.width
            spacing: 20
            Repeater {
                model: sheet.menus.concat(sheet.more).filter(m => m.items.some(i => i.key))
                Column {
                    id: group
                    required property var modelData
                    width: grid.width > 480 ? (grid.width - 20) / 2 : grid.width
                    spacing: 3
                    Text { text: group.modelData.title; bottomPadding: 3; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13; weight: Font.DemiBold } }
                    Repeater {
                        model: group.modelData.items.filter(i => i.key)
                        Item {
                            id: line
                            required property var modelData
                            width: group.width
                            height: 19
                            Text { width: parent.width - 60; elide: Text.ElideRight; text: line.modelData.label; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 12 } }
                            Text { anchors.right: parent.right; text: line.modelData.key; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
                        }
                    }
                }
            }
        }
    }
    Scroller { parent: view.parent; anchors.fill: view; view: view }
}
