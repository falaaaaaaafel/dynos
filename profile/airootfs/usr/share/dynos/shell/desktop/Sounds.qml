import QtQuick
import Quickshell
import Quickshell.Io
import Quickshell.Services.UPower

// The sounds of dynOS, only for moments that matter: the desktop is there, power comes, the battery is nearly empty, something
// is done or cannot be done. build/make-sounds.py makes them. One that comes while another plays does not wait for it.
Item {
    id: sounds
    required property var settings
    readonly property var kept: settings.kept
    readonly property string folder: "/usr/share/sounds/dynos/stereo/"

    function play(name) {
        if (kept.sounds && kept.soundLevel > 0) Quickshell.execDetached(["pw-play", "--media-role=Notification", "--volume=" + Math.min(1, kept.soundLevel).toFixed(2), folder + name + ".wav"])
    }

    // Once in a session, also when the desktop itself starts again.
    Process {
        running: sounds.settings.ready
        command: ["sh", "-c", "mkdir \"$XDG_RUNTIME_DIR/dynos-greeted\" 2>/dev/null"]
        onExited: code => { if (code === 0) greet.restart() }
    }
    Timer { id: greet; interval: 600; onTriggered: sounds.play("desktop-login") }

    readonly property bool plugged: !UPower.onBattery
    readonly property var battery: UPower.displayDevice
    readonly property bool low: !plugged && battery && battery.ready && battery.isLaptopBattery && battery.percentage <= 0.1
    property bool awake: false            // what is so at the start is no news
    Timer { interval: 5000; running: true; onTriggered: sounds.awake = true }
    onPluggedChanged: if (awake && plugged) play("power-plug")
    onLowChanged: if (awake && low) play("battery-low")
}
