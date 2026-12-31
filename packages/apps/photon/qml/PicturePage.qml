import QtQuick
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V
import "Menus.js" as Menus

// How the picture looks. The scope shows its light as it is measured: Light.hpp.
Column {
    id: page
    required property var look
    required property var theatre
    readonly property var player: theatre.player
    readonly property var picture: player.picture
    spacing: 7

    component Tone: Dial { id: tone; property string name; look: page.look; width: page.width; from: -1; value: page.picture[name]; shown: (value > 0 ? "+" : value < 0 ? "−" : "") + Math.round(Math.abs(value) * 100); onMoved: v => page.player.setPicture(tone.name, v) }
    function percent(v) { return Math.round(v * 100) + "" }

    Rectangle {
        width: parent.width
        height: Math.round(width * 0.56)
        radius: Corner.free(height) / 2
        color: "#0c0c0d"
        clip: true
        Scope {
            id: scope
            anchors { fill: parent; margins: 6 }
            kind: page.theatre.prefs.scope
            line: Qt.rgba(1, 1, 1, 0.22)
            Connections { target: page.theatre; function onProbed(picture) { scope.feed(picture) } }
        }
    }
    V.Segments { width: parent.width; look: page.look; items: [{ id: "histogram", label: "Levels" }, { id: "waveform", label: "Wave" }, { id: "parade", label: "Parade" }, { id: "vectors", label: "Vectors" }]; chosen: page.theatre.prefs.scope; onPicked: id => page.theatre.prefer({ scope: id }) }
    Item { width: 1; height: 2 }
    Tone { name: "brightness"; label: "Brightness" }
    Tone { name: "contrast"; label: "Contrast" }
    Tone { name: "gamma"; label: "Midtones" }
    Tone { name: "saturation"; label: "Saturation" }
    Tone { name: "hue"; label: "Hue" }
    Tone { name: "sharp"; label: "Sharpness" }
    Item { width: 1; height: 2 }
    Choice { width: parent.width; look: page.look; label: "Shape"; shown: Menus.ASPECTS.find(a => a[0] === page.picture.aspect)[1]; onOpened: (x, y) => page.theatre.popup(Menus.choice("aspect", Menus.ASPECTS, page.picture.aspect), x, y, page.theatre.run) }
    Choice {
        readonly property var all: [["fast", "Good"], ["sharp", "Best"], ["exact", "Exact Pixels"]]
        width: parent.width; look: page.look; label: "Scaling"; shown: all.find(a => a[0] === page.picture.scaling)[1]
        onOpened: (x, y) => page.theatre.popup(Menus.choice("scaling", all, page.picture.scaling), x, y, page.theatre.run)
    }
    Choice {
        readonly property var all: [["auto", "Automatic"], ["bt.2390", "BT.2390"], ["hable", "Hable"], ["mobius", "Möbius"], ["spline", "Spline"], ["clip", "Cut Off"]]
        width: parent.width; look: page.look; label: "HDR"; shown: all.find(a => a[0] === page.picture.tone)[1]
        onOpened: (x, y) => page.theatre.popup(Menus.choice("tone", all, page.picture.tone), x, y, page.theatre.run)
    }
    Choice {
        readonly property var all: [["auto", "When Needed"], ["yes", "Always"], ["no", "Never"]]
        width: parent.width; look: page.look; label: "Deinterlace"; shown: all.find(a => a[0] === page.picture.deinterlace)[1]
        onOpened: (x, y) => page.theatre.popup(Menus.choice("deinterlace", all, page.picture.deinterlace), x, y, page.theatre.run)
    }
    V.Check { width: parent.width; look: page.look; text: "Smooth motion"; on: page.picture.smooth; onToggled: on => page.player.setPicture("smooth", on) }
    V.Check { width: parent.width; look: page.look; text: "Cut off black bars"; on: page.picture.bars.length > 0; onToggled: page.theatre.run("bars") }
    GlassButton { look: page.look; flat: true; text: "Reset"; onClicked: page.player.resetPicture() }
}
