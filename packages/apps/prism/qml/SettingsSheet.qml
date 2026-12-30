pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"

// How Prism behaves (⌘,). What is chosen here counts at once, in every window.
Sheet {
    id: sheet
    required property var space
    readonly property var prefs: space.prefs
    wide: 520
    title: "Settings"
    buttons: [{ id: "", label: "Done", accent: true }]
    onPressed: close()
    onCancelled: close()
    function close() { space.prefer({ author: author.text.trim() }); open = false }
    Column {
        width: parent.width
        spacing: 10
        Field { id: author; width: parent.width; look: sheet.look; label: "Annotation Name"; lead: 130; text: sheet.prefs.author; onSubmitted: sheet.close() }
        Pair { look: sheet.look; lead: 130; label: "Show PDFs As"; Segments { width: parent.width; look: sheet.look; items: [{ id: "one", label: "Single Page" }, { id: "two", label: "Two Pages" }]; chosen: sheet.prefs.two ? "two" : "one"; onPicked: id => sheet.space.prefer({ two: id === "two" }) } }
        Pair { look: sheet.look; lead: 130; label: "Slideshow"; Segments { width: parent.width; look: sheet.look; items: [2, 3, 5, 8, 12, 20].map(s => ({ id: String(s), label: s + " s" })); chosen: String(sheet.prefs.seconds); onPicked: id => sheet.space.prefer({ seconds: Number(id) }) } }
        Pair { look: sheet.look; lead: 130; label: "History"; GlassButton { look: sheet.inner; text: "Clear History"; onClicked: { sheet.space.prism.forgetAll(); sheet.space.turn++ } } }
        Text { width: parent.width; wrapMode: Text.Wrap; text: "Prism keeps the original of every file that it changes, so you can revert to it. The originals use " + ((sheet.space.turn, sheet.space.prism.kept()) / 1e6).toFixed(1) + "\u00a0MB. Clearing the history deletes them."; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
