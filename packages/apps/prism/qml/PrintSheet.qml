pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look"

// Paper: left what will come out, right how.
Sheet {
    id: sheet
    required property var space
    readonly property var folio: space.folio
    readonly property var p: space.prism.printing
    readonly property bool narrow: width < 680
    property string printer: ""
    readonly property var now: p.printers.find(x => x.id === printer) || p.printers.find(x => x.usual) || p.printers[0] || null
    property string medium: ""
    readonly property var media: now && now.media.length ? now.media : [{ id: "iso_a4_210x297mm", name: "A4", wide: 595.28, high: 841.89, margin: 18 }]
    readonly property var paper: media.find(m => m.id === medium) || media.find(m => now && m.id === now.medium) || media[0]
    property string which: space.picks.length > 1 ? "some" : folio.kind === "pdf" ? "all" : "one"
    property int copies: 1
    property string per: "1"
    property string fit: "fit"
    property string lies: "auto"
    property string sides: "one"
    property bool grey: false
    property bool frames: false
    property bool marks: true
    property int at: 0
    readonly property var how: ({ leaves: which === "all" ? [] : which === "one" ? [folio.currentLeaf] : which === "some" ? space.picks : range(from.text), per: Number(per), fit: fit, lies: lies, wide: paper.wide, high: paper.high, margin: Math.max(paper.margin || 0, 12), frames: frames, marks: marks })
    function range(text) {                // "1-3, 7": the leaves
        const all = []
        for (const part of text.split(",")) { const m = /^\s*(\d+)\s*(?:[-–]\s*(\d+))?\s*$/.exec(part); if (m) for (let i = Number(m[1]); i <= Math.min(folio.count, Number(m[2] || m[1])); ++i) if (i >= 1) all.push(folio.leafAt(i - 1)) }
        return all.length ? all : [folio.currentLeaf]
    }
    readonly property string wish: JSON.stringify(how) // an object made anew is no other wish
    onWishChanged: soon.restart()
    onNowChanged: if (now) p.about(now.id)
    Timer { id: soon; interval: 200; running: true; onTriggered: if (sheet.open) sheet.p.prepare(sheet.folio, sheet.how) }
    Component.onCompleted: p.find()
    Component.onDestruction: p.done()
    Connections { target: sheet.p; function onPrinted(number) { sheet.open = false; sheet.space.notice("Sent to the printer.", "Job " + number) } }
    wide: 760
    title: "Print"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: p.busy ? "Printing…" : "Print", accent: true, off: !now || !p.sheets || p.busy || soon.running }]
    onCancelled: open = false
    onPressed: id => { if (!id) open = false; else p.print({ printer: now.id, media: paper.id, copies: copies, colour: !grey, sides: sides, title: folio.title }) }

    Item {
        width: parent.width
        height: sheet.narrow ? view.height : Math.min(Math.max(372, column.height), sheet.height - 150)
        Item {
            id: look_
            visible: !sheet.narrow
            width: 280
            height: parent.height
            Rectangle { anchors { fill: parent; bottomMargin: 38 } radius: 8; color: sheet.look.dark ? Qt.rgba(0, 0, 0, 0.28) : Qt.rgba(0, 0, 0, 0.06) }
            Item {
                id: hall
                anchors { fill: parent; margins: 14; bottomMargin: 38 + 14 }
                readonly property var s: sheet.p.sheets
                readonly property int i: s ? Math.max(0, Math.min(sheet.at, s.count - 1)) : 0
                readonly property var f: s ? s.leafFacts(s.leafAt(i)) : ({})
                readonly property real k: f.wide ? Math.min(width / f.wide, height / f.high) : 1
                Rectangle { anchors.centerIn: parent; visible: hall.s !== null; width: (hall.f.wide || 0) * hall.k; height: (hall.f.high || 0) * hall.k; color: "#ffffff"; SheetItem { anchors.fill: parent; folio: hall.s; leaf: hall.s ? hall.s.leafAt(hall.i) : 0 } }
                Text { visible: hall.s === null; anchors.centerIn: parent; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: sheet.p.trouble || "Preparing…"; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
            }
            Row { anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom } spacing: 4
                GlassButton { width: 30; height: 30; look: sheet.look; flat: true; glyph: "chevron-left"; hint: "Previous Sheet"; enabled: hall.i > 0; onClicked: sheet.at = hall.i - 1 }
                Text { anchors.verticalCenter: parent.verticalCenter; text: hall.s ? "Sheet " + (hall.i + 1) + " of " + hall.s.count : ""; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
                GlassButton { width: 30; height: 30; look: sheet.look; flat: true; glyph: "chevron-right"; hint: "Next Sheet"; enabled: hall.s !== null && hall.i < hall.s.count - 1; onClicked: sheet.at = hall.i + 1 }
            }
        }
        Flickable {
            id: view
            anchors { left: sheet.narrow ? parent.left : look_.right; leftMargin: sheet.narrow ? 0 : 20; right: parent.right }
            height: sheet.narrow ? Math.min(column.height, sheet.height - 190) : parent.height
            contentHeight: column.height
            clip: true
            Column {
                id: column
                width: view.width
                spacing: 10
                Pair { look: sheet.look; label: "Printer"; Choice { width: parent.width; look: sheet.inner; space: sheet.space; hint: "Printer"; items: sheet.p.printers.length ? sheet.p.printers.map(x => ({ id: x.id, label: x.name })) : [{ id: "", label: sheet.p.looking ? "Looking for Printers…" : "No Printer" }]; chosen: sheet.now ? sheet.now.id : ""; onPicked: id => sheet.printer = id } }
                Text { visible: sheet.now === null && !sheet.p.looking; width: parent.width; wrapMode: Text.Wrap; text: "No printer is set up. You can export as PDF instead."; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
                Text { visible: sheet.now !== null && sheet.now.trouble !== ""; width: parent.width; wrapMode: Text.Wrap; textFormat: Text.PlainText; text: sheet.now ? sheet.now.trouble : ""; color: sheet.look.red; font { family: sheet.look.font; pixelSize: 12 } }
                Pair { look: sheet.look; label: "Copies"; Row { spacing: 6; GlassButton { width: 32; look: sheet.inner; glyph: "minus"; hint: "Fewer"; enabled: sheet.copies > 1; onClicked: sheet.copies-- } Text { width: 34; height: 32; horizontalAlignment: Text.AlignHCenter; verticalAlignment: Text.AlignVCenter; text: sheet.copies; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13; features: ({ tnum: 1 }) } } GlassButton { width: 32; look: sheet.inner; glyph: "plus"; hint: "More"; enabled: sheet.copies < 999; onClicked: sheet.copies++ } } }
                Pair { look: sheet.look; label: "Pages"; visible: sheet.folio.count > 1; Segments { width: parent.width; look: sheet.look; items: [{ id: "all", label: "All" }, { id: "one", label: "Current" }, { id: "some", label: "Selected", off: sheet.space.picks.length < 1 }, { id: "range", label: "Range" }]; chosen: sheet.which; onPicked: id => { sheet.which = id; if (id === "range") from.input.forceActiveFocus() } } }
                Field { id: from; visible: sheet.which === "range"; width: parent.width; look: sheet.look; label: "Range"; lead: 130; text: "1–" + sheet.folio.count }
                Pair { look: sheet.look; label: "Paper Size"; Choice { width: parent.width; look: sheet.inner; space: sheet.space; hint: "Paper Size"; items: sheet.media.map(m => ({ id: m.id, label: m.name })); chosen: sheet.paper.id; onPicked: id => sheet.medium = id } }
                Pair { look: sheet.look; label: "Orientation"; Segments { width: parent.width; look: sheet.look; items: [{ id: "auto", label: "Automatic" }, { id: "upright", label: "Portrait" }, { id: "sideways", label: "Landscape" }]; chosen: sheet.lies; onPicked: id => sheet.lies = id } }
                Pair { look: sheet.look; label: "Scaling"; Segments { width: parent.width; look: sheet.look; items: [{ id: "fit", label: "Fit" }, { id: "actual", label: "Actual Size" }, { id: "fill", label: "Fill" }]; chosen: sheet.fit; onPicked: id => sheet.fit = id } }
                Pair { look: sheet.look; label: "Pages per Sheet"; Segments { width: parent.width; look: sheet.look; items: ["1", "2", "4", "6", "9", "16"].map(n => ({ id: n, label: n })); chosen: sheet.per; onPicked: id => sheet.per = id } }
                Pair { look: sheet.look; label: "Two-Sided"; visible: sheet.now !== null && sheet.now.bothSides; Segments { width: parent.width; look: sheet.look; items: [{ id: "one", label: "Off" }, { id: "long", label: "Long Edge" }, { id: "short", label: "Short Edge" }]; chosen: sheet.sides; onPicked: id => sheet.sides = id } }
                Check { visible: sheet.now !== null && sheet.now.colour; width: parent.width; look: sheet.look; text: "Black & White"; on: sheet.grey; onToggled: on => sheet.grey = on }
                Check { visible: Number(sheet.per) > 1; width: parent.width; look: sheet.look; text: "Page Border"; on: sheet.frames; onToggled: on => sheet.frames = on }
                Check { width: parent.width; look: sheet.look; text: "Include Annotations"; on: sheet.marks; onToggled: on => sheet.marks = on }
            }
        }
        Scroller { parent: view.parent; anchors.fill: view; view: view }
    }
}
