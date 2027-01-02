pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Everything about one file or folder, and what of it can be changed. Each has a window of its own, so that two can be compared.
AppWindow {
    id: window
    required property var vault
    required property string path
    readonly property var details: vault.details()
    readonly property var entry: details.entry || {}
    readonly property var apps: entry.path && !entry.folder ? vault.apps(entry.mime) : []
    readonly property var opener: apps.find(a => a.standard) || null
    property var shut: ["Preview", "Checksum"] // the parts that are closed
    keeps: "info"
    frame.sideShown: false
    frame.bare: true
    glass: false                          // over other windows their words would be seen through it
    width: 300
    height: 600
    minimumWidth: 268
    minimumHeight: 320
    title: (entry.name || "") + " Info"
    heading: entry.name ? entry.name + " Info" : ""

    function load() { details.open(path, look.dark) }
    function renamed(name) {              // the window goes on with the file
        const why = name === entry.name ? "" : vault.wrongName(name)
        if (why) { field.text = entry.name; wrong = why; return }
        wrong = ""
        if (name !== entry.name) vault.jobs.start("rename", [path], "", [name])
    }
    property string wrong: ""
    Component.onCompleted: { load(); desk.offer(window, () => JSON.stringify([{ title: "File", items: [{ id: "close", label: "Close Window", key: "⌘W" }] }]), id => { if (id === "close") window.close() }) }
    Component.onDestruction: details.close()
    Connections { target: window.vault.jobs; function onFinished(made, into, verb) { if (verb === "rename" && made.length === 1 && made[0].slice(0, made[0].lastIndexOf("/")) === window.path.slice(0, window.path.lastIndexOf("/")) && !window.vault.entry(window.path).path) window.path = made[0]; window.load() } }

    component Part: Column {              // one of the parts, with a line above and a name that opens and shuts it
        id: part
        property string name
        default property alias content: inside.data
        readonly property bool open: window.shut.indexOf(name) < 0
        width: parent.width
        spacing: 8
        Rectangle { width: parent.width; height: 1; color: window.look.line }
        Item {
            width: parent.width
            height: 20
            Glyph { anchors.verticalCenter: parent.verticalCenter; name: "chevron-right"; size: 12; line: 2.8; color: window.look.quiet; rotation: part.open ? 90 : 0 }
            Text { x: 18; anchors.verticalCenter: parent.verticalCenter; text: part.name + ":"; color: window.look.text; font { family: window.look.font; pixelSize: 12; weight: Font.Bold } }
            TapHandler { onTapped: window.shut = part.open ? window.shut.concat([part.name]) : window.shut.filter(n => n !== part.name) }
        }
        Column { id: inside; visible: part.open; x: 18; width: parent.width - 18; spacing: 7 }
    }

    FocusScope {
        anchors.fill: parent
        focus: true
        Keys.onPressed: e => { if (e.key === Qt.Key_Escape || (e.key === Qt.Key_W || e.key === Qt.Key_I) && (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) { e.accepted = true; window.close() } }
        Flickable {
            id: view
            anchors.fill: parent
            topMargin: window.frame.barHeight
            contentHeight: column.height + Corner.PAD
            clip: true
            Column {
                id: column
                x: Corner.PAD
                width: view.width - 2 * Corner.PAD
                spacing: 10
                Item {                    // what it is, at a glance
                    width: parent.width
                    height: 48
                    FileIcon { id: icon; size: 44; entry: window.entry.path ? window.entry : null; look: window.look; home: window.vault.home }
                    Column {
                        anchors { left: icon.right; leftMargin: 10; right: parent.right; verticalCenter: icon.verticalCenter }
                        spacing: 2
                        Item {
                            width: parent.width
                            height: 18
                            Text { width: parent.width - big.width - 8; elide: Text.ElideMiddle; textFormat: Text.PlainText; text: window.entry.name || ""; color: window.look.text; font { family: window.look.font; pixelSize: 13; weight: Font.Bold } }
                            Text { id: big; anchors.right: parent.right; text: window.details.sizeText || ""; color: window.look.text; font { family: window.look.font; pixelSize: 13; weight: Font.Bold } }
                        }
                        Text { width: parent.width; elide: Text.ElideRight; text: window.entry.dateText ? "Modified: " + window.entry.dateText : ""; color: window.look.quiet; font { family: window.look.font; pixelSize: 11 } }
                    }
                }
                Dots { look: window.look; colors: window.vault.colours(); on: window.entry.tags || []; onTurned: (name, on) => window.vault.jobs.start("tag", [window.path], "", [], on ? { add: name } : { drop: name }) }
                Part {
                    name: "General"
                    Repeater {
                        model: !window.entry.path ? [] : [["Kind", window.entry.kindText], ["Size", window.details.sizeText || "–"], ["Where", window.path.slice(0, window.path.lastIndexOf("/")) || "/"], ["Created", window.entry.createdText], ["Modified", window.entry.dateText]]
                        Fact { required property var modelData; width: column.width - 18; look: window.look; label: modelData[0]; value: modelData[1] || "–" }
                    }
                }
                Part {
                    name: "More Info"
                    visible: (window.details.facts || []).length > 0
                    Repeater { model: window.details.facts || []; Fact { required property var modelData; width: column.width - 18; look: window.look; label: modelData.label; value: modelData.value } }
                }
                Part {
                    name: "Name & Extension"
                    Field { id: field; width: parent.width; look: window.look; enabled: window.entry.writable !== false; text: window.entry.name || ""; onSubmitted: window.renamed(text.trim()); input.onActiveFocusChanged: if (!input.activeFocus) window.renamed(text.trim()) }
                    Text { visible: text !== ""; width: parent.width; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: window.wrong; color: window.look.red; font { family: window.look.font; pixelSize: 11 } }
                }
                Part {
                    name: "Open with"
                    visible: window.apps.length > 0
                    GlassButton { id: chooser; look: window.look; text: window.opener ? window.opener.name : "Choose…"; opens: true; onClicked: menus.below(chooser, window.apps.map(a => ({ id: a.id, label: a.name, checked: a.standard })), id => { window.vault.setOpener(id, window.path); window.load() }) }
                    Text { width: parent.width; wrapMode: Text.Wrap; text: "Opens all files of this kind."; color: window.look.quiet; font { family: window.look.font; pixelSize: 11 } }
                }
                Part {
                    name: "Preview"
                    visible: window.entry.folder === false
                    Preview { width: parent.width; height: Math.min(300, width / Math.max(0.8, window.details.ratio || 1.2)); look: window.look; details: window.details; home: window.vault.home; onWanted: window.vault.open([window.path]) }
                }
                Part {
                    name: "Sharing & Permissions"
                    visible: window.details.mode >= 0
                    Fact { width: parent.width; look: window.look; label: "Belongs to"; value: window.details.owner || "–" }
                    Rights { width: parent.width; look: window.look; details: window.details; folder: window.entry.folder === true; fixed: window.entry.writable === false; onAllowed: mode => window.vault.jobs.start("allow", [window.path], "", [], { mode: mode }) }
                }
                Part {
                    name: "Checksum"
                    visible: window.entry.folder === false
                    Row { spacing: 6; Repeater { model: ["MD5", "SHA-1", "SHA-256"]; GlassButton { required property string modelData; height: 26; look: window.look; text: modelData; enabled: !(window.details.sums || {})[modelData]; onClicked: window.details.add(modelData) } } }
                    Repeater { model: Object.keys(window.details.sums || {}); Fact { required property string modelData; width: column.width - 18; look: window.look; label: modelData; value: window.details.sums[modelData] || "" } }
                }
            }
        }
        Scroller { anchors.fill: view; view: view }
    }
    MenuLayer { id: menus; parent: window.frame; anchors.fill: parent; look: window.frame.sheetLook }
    Binding { target: window.frame; property: "sheets"; value: menus.there }
}
