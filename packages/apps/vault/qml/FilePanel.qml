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
    readonly property var facts: !entry.path ? [] : [{ label: "Created", value: entry.createdText }, { label: "Modified", value: entry.dateText }].concat(details.facts || [])

    // Not for each file that the arrow keys run past.
    onPathChanged: soon.restart()
    Timer { id: soon; interval: 70; onTriggered: if (panel.path) panel.details.open(panel.path, panel.look.dark); else panel.details.close() }

    Preview {
        id: preview
        width: panel.beside ? words.x - 40 : parent.width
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
        Words { text: panel.entry.name || ""; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; maximumLineCount: 3; color: panel.look.text; font.weight: Font.DemiBold }
        Words { text: [panel.entry.kindText, panel.details.sizeText].filter(t => t).join(" – ") }
        Words { visible: panel.facts.length > 0; topPadding: 8; text: "Information"; color: panel.look.text; font.weight: Font.DemiBold }
        Repeater { model: panel.facts; Fact { required property var modelData; lined: true; width: words.width; look: panel.look; label: modelData.label; value: modelData.value } }
    }
    component Words: Text { textFormat: Text.PlainText; width: parent.width; elide: Text.ElideRight; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 13 } }
    Rectangle { visible: panel.beside; x: words.x - 20; width: 1; height: parent.height; color: panel.look.line }
}
