import QtQuick

// What the document says about itself.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    wide: 460
    title: "Document Properties"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Apply", accent: true }]
    onCancelled: open = false
    onPressed: id => { if (id) folio.setFacts({ title: name.text, author: author.text, subject: subject.text, keywords: words.text, forgets: forget.on }); open = false }
    Column {
        width: parent.width
        spacing: 10
        Field { id: name; width: parent.width; look: sheet.look; label: "Title"; text: sheet.folio.facts.title || ""; onSubmitted: sheet.submit() }
        Field { id: author; width: parent.width; look: sheet.look; label: "Author"; text: sheet.folio.facts.author || ""; onSubmitted: sheet.submit() }
        Field { id: subject; width: parent.width; look: sheet.look; label: "Subject"; text: sheet.folio.facts.subject || ""; onSubmitted: sheet.submit() }
        Field { id: words; width: parent.width; look: sheet.look; label: "Keywords"; text: sheet.folio.facts.keywords || ""; onSubmitted: sheet.submit() }
        Check { id: forget; width: parent.width; look: sheet.look; text: "Remove metadata (dates, apps, hidden details)"; on: sheet.folio.facts.forgets === true; onToggled: on => forget.on = on }
    }
}
