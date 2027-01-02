pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Tidying the Downloads: what would go where, before anything moves. And the way back from the last time.
Sheet {
    id: sheet
    required property var vault
    property string by: "kind"
    property string age: "0"              // days
    property var plan: ({ groups: [], what: [], folders: [], wrong: "" })
    property int before: 0                // how many of the last time can still be put back
    readonly property int count: plan.what.length
    signal started(string verb, var files, string into, var folders)

    function look_() { plan = vault.tidying(by, Number(age)); before = vault.untidies() }
    function ask() { look_(); open = true }
    onByChanged: if (open) look_()
    onAgeChanged: if (open) look_()

    wide: 480
    title: "Tidy Up Downloads"
    text: "Loose files go into folders by kind. Folders stay as they are, and nothing is deleted."
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: count === 0 ? "Move" : count === 1 ? "Move 1 File" : "Move " + count + " Files", accent: true, off: count === 0 }]
    onCancelled: open = false
    onPressed: id => { const now = plan; open = false; if (id) started("tidy", now.what, vault.downloads(), now.folders) }
    extra: GlassButton { visible: sheet.before > 0; look: sheet.look; text: "Undo Last Time"; onClicked: { sheet.open = false; sheet.started("untidy", [], "", []) } }

    Column {
        width: parent.width
        spacing: 10
        Segments { width: parent.width; look: sheet.look; chosen: sheet.by; onPicked: id => sheet.by = id; items: [{ id: "kind", label: "By Kind" }, { id: "year", label: "By Year and Kind" }] }
        Segments { width: parent.width; look: sheet.look; chosen: sheet.age; onPicked: id => sheet.age = id; items: [{ id: "0", label: "All" }, { id: "7", label: "Older Than a Week" }, { id: "30", label: "Older Than a Month" }] }
        Rectangle {
            width: parent.width
            height: Math.max(64, Math.min(230, sheet.height - 360, list.contentHeight + 12))
            radius: Corner.free(Math.min(height, 60))
            color: sheet.look.card
            border { width: 1; color: sheet.look.line }
            ListView {
                id: list
                anchors { fill: parent; margins: 6 }
                clip: true
                model: sheet.plan.groups
                delegate: Item {
                    id: line
                    required property var modelData
                    width: list.width
                    height: 46
                    Glyph { id: box; x: 8; anchors.verticalCenter: parent.verticalCenter; name: "folder"; size: 20; color: sheet.look.accent }
                    Text { id: name; anchors { left: box.right; leftMargin: 10; right: many.left; rightMargin: 8 } y: 6; elide: Text.ElideRight; textFormat: Text.PlainText; text: line.modelData.folder; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13; weight: Font.Medium } }
                    Text { anchors { left: name.left; right: parent.right; rightMargin: 8; top: name.bottom; topMargin: 2 } elide: Text.ElideRight; textFormat: Text.PlainText; text: line.modelData.files.join(", ") + (line.modelData.more ? " and " + line.modelData.more + " more" : ""); color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 11 } }
                    Text { id: many; anchors { right: parent.right; rightMargin: 8; baseline: name.baseline } text: line.modelData.count + (line.modelData.count === 1 ? " file, " : " files, ") + line.modelData.sizeText; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
                }
            }
            Scroller { anchors.fill: list; view: list }
            Text { anchors.centerIn: parent; width: parent.width - 24; visible: sheet.count === 0; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: sheet.plan.wrong || (sheet.age === "0" ? "Nothing to tidy. What came in the last minute has to wait." : "Nothing here is that old."); color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 13 } }
        }
    }
}
