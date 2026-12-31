pragma ComponentBehavior: Bound
import QtQuick

// A file with its preview and what there is to say about it; in the gallery and at the end of the columns.
Item {
    id: panel
    required property var look
    required property var vault
    property string path: ""
    property bool beside: false           // the facts to the right of the picture, not below it
    readonly property var details: vault.details()
    readonly property var entry: details.entry || {}
    Component.onDestruction: details.close() // else a large folder is measured to the end for nobody
    readonly property var facts: !entry.path ? [] : [{ label: "Kind", value: entry.kindText }, { label: "Size", value: details.sizeText || "–" }].concat(details.facts || [], [{ label: "Created", value: entry.createdText }, { label: "Modified", value: entry.dateText }])

    // Not for each file that the arrow keys run past.
    onPathChanged: soon.restart()
    Timer { id: soon; interval: 70; onTriggered: if (panel.path) panel.details.open(panel.path, panel.look.dark); else panel.details.close() }

    Preview {
        id: preview
        width: panel.beside ? words.x - 20 : parent.width
        height: panel.beside ? parent.height : Math.max(80, Math.min(parent.height - words.height - 16, width / Math.max(0.8, panel.details.ratio || 1.2)))
        look: panel.look
        details: panel.details
        home: panel.vault.home
        onWanted: panel.vault.open([panel.path])
    }
    Column {
        id: words
        x: panel.beside ? parent.width - width : 0
        y: panel.beside ? 8 : preview.height + 16
        width: panel.beside ? 230 : parent.width
        spacing: 6
        Text { width: parent.width; text: panel.entry.name || ""; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; maximumLineCount: 3; elide: Text.ElideRight; color: panel.look.text; font { family: panel.look.font; pixelSize: 15; weight: Font.DemiBold } bottomPadding: 4 }
        Repeater { model: panel.facts; Fact { required property var modelData; width: words.width; look: panel.look; label: modelData.label; value: modelData.value } }
    }
}
