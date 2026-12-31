import QtQuick
import "Beat.js" as Law

// Lies in a window in which things move, and tells the clock when it draws (Beat.js).
Item {
    id: pulse
    property int last: 0
    property var heard: null
    function draws() { pulse.last = Law.drawn(pulse.last, Date.now()) }
    Window.onWindowChanged: {
        if (pulse.heard) pulse.heard.afterAnimating.disconnect(pulse.draws)
        pulse.heard = Window.window && Window.window.afterAnimating ? Window.window : null
        if (pulse.heard) pulse.heard.afterAnimating.connect(pulse.draws)
    }
}
