import QtQuick
import Quickshell
import Quickshell.Io

// The sounds of dynOS, only for moments that matter: the desktop is there, something is done or cannot be done. The island
// plays those of the charger and the battery. build/make-sounds.py makes them. One that comes while another plays does not
// wait for it.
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
}
