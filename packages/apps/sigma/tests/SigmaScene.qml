import QtQuick
import "../shell/kit"
import "../shell/look"
import "../apps/sigma"

// The calculator, small and light on the left, large and dark on the right.
Rectangle {
    id: scene
    implicitWidth: 900
    implicitHeight: 480
    color: "#8fb4e8"
    property int phase: 0
    component Desk: AppFrame {
        id: frame
        property bool dark: false
        property alias view: view
        look: Look { dark: frame.dark }
        title: ""
        sideShown: false
        SigmaView { id: view; anchors { fill: parent; topMargin: frame.barHeight } look: frame.look; science: frame.dark }
    }
    Desk { id: small; x: 20; y: 10; width: 268; height: 460 }
    Desk { id: large; x: 310; y: 10; width: 560; height: 460; dark: true }
    function at(t) {
        if (phase < 1) { phase = 1; for (const c of ["1", "2", "×", "3", "4", ".", "5"]) small.view.press(c); large.view.type("G×5.9722e24÷6371000²") }
        if (t > 0.6 && phase < 2) { phase = 2; small.view.tap("="); large.view.tap("×") }
        if (t > 1.6 && phase < 3) { phase = 3; large.view.press("="); }
    }
}
