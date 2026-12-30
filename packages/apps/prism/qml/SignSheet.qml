pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner

// A signature: written with the pointer, or taken from a photo of paper.
Sheet {
    id: sheet
    required property var space
    property var strokes: []
    property bool free: false             // it writes while the pointer moves, without pressing: easier on a trackpad
    readonly property bool any: strokes.some(s => s.length > 4)
    wide: 560
    title: "New Signature"
    text: free ? "Move the pointer over the field to sign. Pause to lift the pen." : "Sign in the field."
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Done", accent: true, off: !any }]
    onCancelled: open = false
    onPressed: id => { if (id) { const made = space.prism.addSignature(strokes); if (made) done(made) } open = false }
    function done(id) { const s = space.prism.signatures.find(x => x.id === id) || space.prism.signatures[space.prism.signatures.length - 1]; if (!s || !space.bench) return; space.marking = true; space.bench.setSignature(s); space.bench.tool = "sign"; space.notice("Click the page to place it.", "") }
    extra: Row { spacing: 8
        GlassButton { look: sheet.inner; text: "From Image…"; onClicked: { const had = sheet.space.prism.signatures.length; sheet.space.prism.chooser.open("Choose an Image of a Signature", "pictures", false, urls => { photo.had = had; photo.enabled = true; sheet.space.prism.signatureFrom(urls[0]) }) } }
        GlassButton { look: sheet.inner; text: "Clear"; enabled: sheet.any; onClicked: sheet.strokes = [] }
    }
    Connections { id: photo; property int had: 0; enabled: false; target: sheet.space.prism; function onSignaturesChanged() { const all = sheet.space.prism.signatures; if (all.length > photo.had) { photo.enabled = false; sheet.open = false; sheet.done(all[all.length - 1].id) } } }
    Column {
        width: parent.width
        spacing: 10
        Rectangle {
            width: parent.width
            height: 190
            radius: Corner.free(60)
            color: "#ffffff"
            border { width: 1; color: sheet.look.line }
            Rectangle { x: 24; width: parent.width - 48; y: parent.height - 48; height: 1; color: "#d0d0d5" }
            InkItem { anchors.fill: parent; strokes: sheet.strokes; colour: "#14213d" }
            MouseArea {
                id: pen
                anchors.fill: parent
                hoverEnabled: true
                preventStealing: true
                cursorShape: Qt.CrossCursor
                property bool down: false
                function add(x, y) { const all = sheet.strokes.slice(); if (!down || !all.length) { all.push([x, y]); down = true } else all[all.length - 1] = all[all.length - 1].concat([x, y]); sheet.strokes = all }
                onPressed: m => { down = false; add(m.x, m.y) }
                onPositionChanged: m => { if (pressed || sheet.free) { add(m.x, m.y); if (sheet.free) lift.restart() } }
                onReleased: down = false
                onExited: down = false
                Timer { id: lift; interval: 220; onTriggered: if (sheet.free) pen.down = false }
            }
        }
        Check { width: parent.width; look: sheet.look; text: "Sign Without Clicking"; on: sheet.free; onToggled: on => sheet.free = on }
        Text { width: parent.width; wrapMode: Text.Wrap; text: ({ encrypted: "Signatures stay on this computer, encrypted with a key from your keyring.", open: "Signatures stay on this computer. There is no keyring, so they are not encrypted. Only your account can read them.", shut: "The keyring is locked. Saved signatures cannot be used until it is unlocked." })[sheet.space.prism.seals]; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
    }
}
