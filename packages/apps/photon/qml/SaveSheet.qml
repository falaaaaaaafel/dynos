import QtQuick
import "../vault" as V

// Save: exactly and in a moment, by encoding only the few pictures around the cuts, where the film allows it. Otherwise at the
// key frames by copying, or exactly by encoding all of it. It says which, and what it costs.
V.Sheet {
    id: sheet
    required property var theatre
    readonly property var cutter: theatre.player.cutter
    readonly property var how: cutter.saving
    property bool exact: false
    property bool elsewhere: false        // Save As
    wide: 460
    title: elsewhere ? "Save As" : "Save Changes"
    text: how.ready !== true ? "Looking for the key frames…"
        : how.smart === true ? "Every cut is exactly where you put it. " + (how.again > 0.01 ? "Only " + (how.again < 10 ? how.again.toFixed(1) : Math.round(how.again)) + " s around the cuts are encoded again, the rest is copied without loss." : "Nothing is encoded again, so it is quick and nothing is lost.")
        : how.lossless !== true ? "The film is encoded again, because " + how.why + "."
        : exact ? "Every cut is exactly where you put it. The film is encoded again, which takes a while and costs a little quality."
        : how.moved > 0.001 ? "Nothing is encoded again, so it is quick and nothing is lost. The cuts move to the nearest key frame, by " + how.moved.toFixed(2) + " s at most."
        : "Nothing is encoded again, so it is quick and nothing is lost."
    buttons: [{ id: "", label: "Cancel" }].concat(elsewhere ? [] : [{ id: "as", label: "Save As…", off: how.ready !== true }], [{ id: "save", label: elsewhere ? "Choose Place…" : "Replace Original", accent: true, off: how.ready !== true }])
    onOpenChanged: if (open) { exact = false; cutter.prepare() }
    onCancelled: open = false
    onPressed: id => { open = false; if (id) theatre.saveTo(id === "as" || elsewhere, how.smart !== true && (how.lossless !== true || exact)) }

    V.Segments { visible: sheet.how.ready === true && sheet.how.lossless === true && sheet.how.smart !== true; width: parent.width; height: visible ? 28 : 0; look: sheet.look; items: [{ id: "fast", label: "At Key Frames" }, { id: "exact", label: "Exact" }]; chosen: sheet.exact ? "exact" : "fast"; onPicked: id => sheet.exact = id === "exact" }
}
