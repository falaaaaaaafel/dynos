pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"

// How Vault behaves (⌘,). What is chosen here counts at once, in every window. See Space.prefs.
SettingsWindow {
    id: window
    required property var vault
    required property var space           // of the window in front
    readonly property var prefs: space ? space.prefs : ({})
    readonly property var options: space && space.pane ? space.pane.options : ({})
    readonly property var away: prefs.away || []
    title: "Vault Settings"
    parts: [{ id: "general", label: "General", glyph: "settings" }, { id: "tags", label: "Tags", glyph: "tag" }, { id: "sidebar", label: "Sidebar", glyph: "panel-left" }, { id: "advanced", label: "Advanced", glyph: "settings-2" }]
    function prefer(some) { if (space) space.prefer(some) }
    function show(id, on) { prefer({ away: on ? away.filter(a => a !== id) : away.concat([id]) }) }

    component Part: Column {              // what belongs to one of them
        property string name
        visible: window.part === name
        width: parent ? parent.width : 0
        spacing: 8
    }
    component Words: Text { textFormat: Text.PlainText; color: window.look.text; width: parent ? parent.width : 0; wrapMode: Text.Wrap; font { family: window.look.font; pixelSize: 13 } }
    component Choice: Column {            // a question with one of several answers, in a menu
        id: choice
        property string label
        property var of: []               // [{ id, label }]
        property string chosen
        signal picked(string id)
        readonly property var now: of.find(i => i.id === chosen)
        width: parent ? parent.width : 0
        spacing: 6
        bottomPadding: 8
        Words { text: choice.label }
        Rectangle { width: opener.width; height: opener.height; radius: height / 2; color: window.look.dark ? Qt.rgba(1, 1, 1, 0.1) : Qt.rgba(0, 0, 0, 0.06); GlassButton { id: opener; flat: true; look: window.look; opens: true; text: choice.now ? choice.now.label : ""; hint: choice.label; onClicked: window.popup.below(opener, choice.of.map(i => ({ id: i.id, label: i.label, checked: i.id === choice.chosen })), id => choice.picked(id)) } }
    }
    component Tick: Check { look: window.look; width: parent ? parent.width : 0 }
    component Shown: Tick { property string name; on: window.away.indexOf(name) < 0; onToggled: on => window.show(name, on) } // it is in the sidebar
    component Title: Words { topPadding: 6; color: window.look.quiet; font { family: window.look.font; pixelSize: 11; weight: Font.DemiBold } }

    Part {
        name: "general"
        Choice {
            label: "New Vault windows show:"
            of: [{ id: "", label: "Home" }, { id: "recent:", label: "Recents" }, { id: "Desktop", label: "Desktop" }, { id: "Documents", label: "Documents" }, { id: "Downloads", label: "Downloads" }]
            chosen: window.prefs.start || ""
            onPicked: id => window.prefer({ start: id })
        }
        Tick { text: "Open folders in tabs instead of new windows"; on: window.prefs.inTabs !== false; onToggled: on => window.prefer({ inTabs: on }) }
        Words { x: 24; width: parent.width - x; text: "⌘-double-click a folder to open it in a tab or a window of its own."; color: window.look.quiet; font { family: window.look.font; pixelSize: 11 } }
    }
    Part {
        name: "tags"
        Words { text: "Show these tags in the sidebar:"; bottomPadding: 4 }
        Repeater {
            model: window.vault.colours()
            Item {
                id: tag
                required property var modelData
                width: parent.width
                height: 24
                Rectangle { id: dot; anchors.verticalCenter: parent.verticalCenter; width: 12; height: 12; radius: 6; color: tag.modelData.colour }
                Shown { x: 22; width: parent.width - x; anchors.verticalCenter: parent.verticalCenter; name: "tag:" + tag.modelData.name; text: tag.modelData.name }
            }
        }
    }
    Part {
        name: "sidebar"
        spacing: 4
        Words { text: "Show these items in the sidebar:" }
        Title { text: "Favorites" }
        Shown { name: "recent:"; text: "Recents" }
        Repeater {
            model: window.vault.places.usual()
            Tick {
                required property var modelData
                text: modelData.name
                on: { window.vault.places.sections; return window.vault.places.isFavourite(modelData.location) }
                onToggled: on => on ? window.vault.places.addFavourite(modelData.location) : window.vault.places.dropFavourite(modelData.location)
            }
        }
        Title { text: "Locations" }
        Shown { name: "home"; text: "Home" }
        Shown { name: "computer"; text: "Computer" }
        Shown { name: "disks"; text: "External disks" }
        Shown { name: "servers"; text: "Servers and phones" }
        Shown { name: "trash"; text: "Trash" }
        Title { text: "Tags" }
        Shown { name: "tags"; text: "Tags" }
    }
    Part {
        name: "advanced"
        Tick { text: "Show hidden files"; on: window.options.hidden === true; enabled: window.space !== null; onToggled: window.space.run("hidden") }
        Tick { text: "Show warning before emptying the Trash"; on: window.prefs.warns !== false; onToggled: on => window.prefer({ warns: on }) }
        Tick { text: "Keep folders on top when sorting by name"; on: window.options.foldersFirst !== false; enabled: window.space !== null; onToggled: window.space.run("folders-first") }
        Tick { text: "Every folder keeps its own view"; on: window.prefs.ownViews === true; onToggled: on => window.prefer({ ownViews: on }) }
        Item { width: 1; height: 4 }
        Choice {
            label: "When performing a search:"
            of: [{ id: "all", label: "Search This Computer" }, { id: "here", label: "Search the Current Folder" }]
            chosen: window.prefs.everywhere ? "all" : "here"
            onPicked: id => window.prefer({ everywhere: id === "all" })
        }
    }
}
