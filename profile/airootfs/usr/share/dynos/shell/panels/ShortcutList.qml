import QtQuick
import "../menus/Shortcuts.js" as Shortcuts

// Every shortcut of dynOS at a glance: what it does at the left, its keys at the right, as in the menus.
Row {
    id: list
    required property var look
    padding: 28
    bottomPadding: 12
    spacing: 40
    Repeater {
        model: Shortcuts.COLUMNS
        Column {
            required property var modelData
            width: 268
            spacing: 18
            Repeater {
                model: modelData
                Column {
                    required property var modelData
                    width: 268
                    spacing: 1
                    Text { text: modelData.title; bottomPadding: 6; color: list.look.text; font { family: list.look.font; pixelSize: 15; weight: Font.DemiBold } }
                    Repeater {
                        model: modelData.rows
                        Item {
                            required property var modelData
                            width: 268
                            height: 22
                            Text { anchors { left: parent.left; right: keys.left; rightMargin: 8; verticalCenter: parent.verticalCenter } elide: Text.ElideRight; text: modelData[0]; color: list.look.text; font { family: list.look.font; pixelSize: 13 } }
                            Text { id: keys; anchors { right: parent.right; verticalCenter: parent.verticalCenter } text: modelData[1]; color: list.look.quiet; font { family: list.look.font; pixelSize: 13 } }
                        }
                    }
                }
            }
        }
    }
}
