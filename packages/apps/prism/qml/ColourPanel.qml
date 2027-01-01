pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Colours read from the page: how they are written, and what they are as light.
Item {
    id: panel
    required property var look
    required property var space
    property color live: "transparent"
    property var kept: []                 // the newest first
    readonly property color shown: live.a > 0 ? live : kept.length ? kept[0] : "#808080"
    readonly property var words: space.prism.colour(shown)
    function take(colour, keeps, quiet) {
        live = colour || "transparent"
        if (keeps || quiet || !colour) return
        kept = [colour].concat(kept.filter(c => !Qt.colorEqual(c, colour))).slice(0, 24)
        live = "transparent"
    }
    Connections { target: panel.space.prism; function onScreenPicked(colour) { if (panel.space.front) panel.take(colour, false, false) } }

    component Way: Item {
        id: way
        property string label: ""
        property string value: ""
        width: parent ? parent.width : 0
        height: 24
        Text { width: 58; anchors.verticalCenter: parent.verticalCenter; text: way.label; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 12 } }
        Text { x: 62; anchors.verticalCenter: parent.verticalCenter; width: parent.width - 92; elide: Text.ElideRight; text: way.value; color: panel.look.text; font { family: panel.look.font; pixelSize: 12; features: ({ tnum: 1 }) } }
        GlassButton { anchors { right: parent.right; verticalCenter: parent.verticalCenter } width: 26; height: 24; look: panel.look; flat: true; glyph: "copy"; hint: "Copy " + way.label; onClicked: { panel.space.store.copy(way.value); panel.space.notice(way.value + " is on the clipboard.", "") } }
    }
    Flickable {
        id: view
        anchors { fill: parent; leftMargin: 1 }
        topMargin: panel.space.frame.barHeight
        contentHeight: column.height + 2 * Corner.PAD
        clip: true
        Column {
            id: column
            x: Corner.PAD
            y: Corner.PAD
            width: view.width - 2 * Corner.PAD
            spacing: 6
            Rectangle { width: parent.width; height: 64; radius: Corner.free(64); color: panel.shown; border { width: 1; color: panel.look.line } }
            Item { width: 1; height: 2 }
            Way { label: "Hex"; value: panel.words.hex }
            Way { label: "RGB"; value: panel.words.rgb }
            Way { label: "HSL"; value: panel.words.hsl }
            Way { label: "OKLCH"; value: panel.words.oklch }
            Text { topPadding: 8; text: "Spectrum"; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; weight: Font.DemiBold } }
            Item {                        // the spectrum, and where on it this colour is
                width: parent.width
                height: 30
                Row { y: 8; Repeater { model: 116; Rectangle { required property int index; width: column.width / 116; height: 14; color: panel.space.prism.ofWavelength(401.25 + index * 2.5) } } }
                Rectangle { visible: panel.words.wavelength > 0; x: Math.max(0, Math.min(parent.width - 2, (panel.words.wavelength - 400) / 290 * parent.width)); y: 4; width: 2; height: 22; color: panel.look.text }
            }
            Text { width: parent.width; wrapMode: Text.Wrap; text: panel.words.wavelength > 0 ? "Dominant wavelength: " + panel.words.spectral : panel.words.spectral; color: panel.look.text; font { family: panel.look.font; pixelSize: 12 } }
            Text { topPadding: 8; text: "Contrast"; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; weight: Font.DemiBold } }
            Fact { width: parent.width; look: panel.look; label: "On White"; value: panel.words.onWhite }
            Fact { width: parent.width; look: panel.look; label: "On Black"; value: panel.words.onBlack }
            Fact { visible: panel.kept.length > 1; width: parent.width; look: panel.look; label: "Last Two"; value: { if (panel.kept.length < 2) return ""; const c = panel.space.prism.contrast(panel.kept[0], panel.kept[1]); return c.toFixed(1) + ":1, " + (c >= 7 ? "good for any text" : c >= 4.5 ? "good for text" : c >= 3 ? "only for large text" : "too low for text") } }
            Text { topPadding: 8; visible: panel.kept.length > 0; text: "Saved Colors"; color: panel.look.quiet; font { family: panel.look.font; pixelSize: 11; weight: Font.DemiBold } }
            Flow {
                width: parent.width
                spacing: 7
                Repeater { model: panel.kept; Item { id: one; required property var modelData; width: 24; height: 24; activeFocusOnTab: true; Accessible.role: Accessible.Button; Accessible.name: String(modelData); Keys.onSpacePressed: panel.take(modelData, false, false); Swatch { anchors.centerIn: parent; size: 22; look: panel.look; colour: one.modelData } Rectangle { anchors.fill: parent; radius: 12; color: "transparent"; visible: one.activeFocus; border { width: 2; color: panel.look.accent } } TapHandler { onTapped: panel.take(one.modelData, false, false) } } }
            }
            Item { width: 1; height: 4 }
            Row { spacing: 8
                GlassButton { look: panel.space.plain; text: "Pick Color"; on: panel.space.picking; onClicked: panel.space.picking = !panel.space.picking }
                GlassButton { look: panel.space.plain; text: "Pick from Screen"; onClicked: panel.space.prism.pickScreen() }
            }
            GlassButton { visible: panel.kept.length > 1; look: panel.space.plain; text: "Copy All"; onClicked: { panel.space.store.copy(panel.kept.map(c => panel.space.prism.colour(c).hex).join("\n")); panel.space.notice(panel.kept.length + " colors are on the clipboard.", "") } }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
