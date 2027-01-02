pragma ComponentBehavior: Bound
import QtQuick
import Quickshell
import Quickshell.Wayland
import "../look/Corner.js" as Corner

// Round corners of the screen itself: four small black pictures that are drawn once and never again, so they cost no more than their few
// pixels. A surface over the whole screen would be put together again with every change below it. None while an app fills the screen, so
// that a film or a game may go to the display without the compositor.
Variants {
    id: round
    required property var desk
    readonly property var compositor: desk.compositor
    readonly property real size: Corner.SIDE
    readonly property bool wanted: desk.settings.kept.roundScreen && !compositor.here.some(w => w.fullscreen > 1)
    model: wanted ? [].concat(...Quickshell.screens.map(s => [[0, 0], [1, 0], [0, 1], [1, 1]].map(at => ({ screen: s, right: at[0], bottom: at[1] })))) : []

    // What is left of a square when its corner is as round as `Corner` says.
    function outline(size) {
        const points = []
        for (let i = 0; i <= 24; ++i) { const down = size * i / 24; points.push(Corner.inset(size, down).toFixed(2) + " " + down.toFixed(2)) }
        return "M0 0L" + points.join("L") + "Z"
    }

    PanelWindow {
        id: one
        required property var modelData
        screen: modelData.screen
        anchors { left: !modelData.right; right: !!modelData.right; top: !modelData.bottom; bottom: !!modelData.bottom }
        implicitWidth: round.size
        implicitHeight: round.size
        color: "transparent"
        exclusionMode: ExclusionMode.Ignore
        mask: Region {}
        WlrLayershell.namespace: "dynos-round"
        WlrLayershell.layer: WlrLayer.Overlay
        Image {
            anchors.fill: parent
            rotation: one.modelData.right ? one.modelData.bottom ? 180 : 90 : one.modelData.bottom ? 270 : 0
            sourceSize: Qt.size(round.size * 4, round.size * 4)
            source: "data:image/svg+xml;utf8,<svg xmlns='http://www.w3.org/2000/svg' viewBox='0 0 " + round.size + " " + round.size + "'><path d='" + round.outline(round.size) + "'/></svg>"
        }
    }
}
