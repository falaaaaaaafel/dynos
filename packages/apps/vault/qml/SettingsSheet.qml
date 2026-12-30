pragma ComponentBehavior: Bound
import QtQuick

// How Vault behaves (⌘,). What is chosen here counts at once, in every window. See Space.prefs.
Sheet {
    id: sheet
    required property var space
    readonly property var prefs: space.prefs
    readonly property var options: space.pane ? space.pane.options : ({})
    wide: 560
    title: "Settings"
    buttons: [{ id: "", label: "Done", accent: true }]
    onPressed: open = false
    onCancelled: open = false

    component Line: Item {                // the words at the left, or above where the window is narrow
        id: line
        property string label: ""
        property var of: []               // rows of what there is to choose from, for a narrow window; in a wide one they are one row
        property string chosen: ""
        signal picked(string id)
        readonly property bool tight: width < 480
        width: parent.width
        height: end.height + (tight ? 26 : 4)
        Text { y: line.tight ? 2 : (line.height - height) / 2; text: line.label; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13 } }
        Column {
            id: end
            width: line.tight ? line.width : line.width - 140
            spacing: 4
            anchors { right: parent.right; bottom: parent.bottom; bottomMargin: 2 }
            Repeater { model: line.tight ? line.of : [line.of.reduce((all, row) => all.concat(row), [])]; Segments { required property var modelData; width: end.width; look: sheet.look; items: modelData; chosen: line.chosen; onPicked: id => line.picked(id) } }
        }
    }
    component Tick: Check { look: sheet.look; width: parent.width }

    Column {
        width: parent.width
        spacing: 8
        Line {
            label: "New windows show"
            of: [[{ id: "", label: "Home" }, { id: "recent:", label: "Recents" }, { id: "Desktop", label: "Desktop" }], [{ id: "Documents", label: "Documents" }, { id: "Downloads", label: "Downloads" }]]
            chosen: sheet.prefs.start
            onPicked: id => sheet.space.prefer({ start: id })
        }
        Line {
            label: "Searches begin in"
            of: [[{ id: "here", label: "This Folder" }, { id: "all", label: "Everywhere" }]]
            chosen: sheet.prefs.everywhere ? "all" : "here"
            onPicked: id => sheet.space.prefer({ everywhere: id === "all" })
        }
        Item { width: 1; height: 2 }
        Tick { text: "Every folder keeps its own view"; on: sheet.prefs.ownViews; onToggled: on => sheet.space.prefer({ ownViews: on }) }
        Tick { text: "Folders before files"; on: sheet.options.foldersFirst !== false; onToggled: sheet.space.run("folders-first") }
        Tick { text: "Show hidden files"; on: sheet.options.hidden === true; onToggled: sheet.space.run("hidden") }
        Tick { text: "Ask before the Trash is emptied"; on: sheet.prefs.warns; onToggled: on => sheet.space.prefer({ warns: on }) }
    }
}
