pragma ComponentBehavior: Bound
import QtQuick

// Who may open the document, and what others may do with it. AES with 256 bits.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    readonly property bool has: space.now.locked
    property bool prints: folio.facts.mayPrint !== false
    property bool copies: folio.facts.mayCopy !== false
    property bool changes: folio.facts.mayChange !== false
    readonly property bool same: one.text === two.text
    wide: 460
    title: "Password and Permissions"
    text: "Nobody can open the document without its password, not even you. Keep it in a safe place."
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Set", accent: true, off: !one.text && !owner.text || !same }]
    onCancelled: open = false
    onPressed: id => { if (id) { folio.setLock({ open: one.text, owner: owner.text, print: prints, copy: copies, change: changes }); space.notice("The password will be set when you save.", "") } open = false }
    extra: Check { visible: sheet.has; look: sheet.look; text: "Remove Password"; on: false; onToggled: { sheet.folio.setLock({}); sheet.open = false; sheet.space.notice("The password will be removed when you save.", "") } }
    Column {
        width: parent.width
        spacing: 10
        Field { id: one; width: parent.width; look: sheet.look; label: "Open Password"; lead: 130; secret: true; onSubmitted: two.input.forceActiveFocus() }
        Field { id: two; width: parent.width; look: sheet.look; label: "Verify"; lead: 130; secret: true; onSubmitted: sheet.submit() }
        Text { visible: !sheet.same && two.text !== ""; x: 130; text: "The passwords do not match."; color: sheet.look.red; font { family: sheet.look.font; pixelSize: 12 } }
        Field { id: owner; width: parent.width; look: sheet.look; label: "Owner Password"; lead: 130; secret: true; onSubmitted: sheet.submit() }
        Item { width: 1; height: 1 }
        Check { width: parent.width; look: sheet.look; text: "Allow Printing"; on: sheet.prints; onToggled: on => sheet.prints = on }
        Check { width: parent.width; look: sheet.look; text: "Allow Copying Text and Images"; on: sheet.copies; onToggled: on => sheet.copies = on }
        Check { width: parent.width; look: sheet.look; text: "Allow Changes"; on: sheet.changes; onToggled: on => sheet.changes = on }
        Text { width: parent.width; wrapMode: Text.Wrap; text: "Other apps are asked to respect these permissions. Only an open password really protects the document."; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
