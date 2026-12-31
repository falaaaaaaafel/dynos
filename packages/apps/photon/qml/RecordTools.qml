import QtQuick
import "../../shell/kit"

// In the bar while the screen is recorded, when that is all that is left of the window.
Row {
    id: tools
    required property var look
    required property var recorder
    spacing: 8
    GlassButton { visible: tools.recorder.state === "recording" || tools.recorder.state === "paused"; look: tools.look; glyph: tools.recorder.state === "paused" ? "play" : "pause"; hint: tools.recorder.state === "paused" ? "Go On" : "Pause"; onClicked: tools.recorder.pause(tools.recorder.state === "recording") }
    GlassButton {
        look: tools.look
        text: tools.recorder.state === "counting" ? "Cancel" : "Stop"
        enabled: tools.recorder.state !== "finishing"
        onClicked: if (tools.recorder.state === "counting") tools.recorder.giveUp(); else tools.recorder.finish()
        implicitWidth: 74
    }
}
