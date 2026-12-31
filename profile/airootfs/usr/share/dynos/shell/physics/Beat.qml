import QtQuick
import "Beat.js" as Law

// What moves things, once for every picture. `tick` says how much time this one is after the last, by the one clock of all (Beat.js).
FrameAnimation {
    id: beat
    property int last: 0
    property bool fresh: true             // it has only just set off: there is no time since the last picture
    signal tick(real dt)
    onRunningChanged: if (beat.running) { beat.last = Law.now(); beat.fresh = true }
    onTriggered: {
        beat.last = Law.next(beat.last, beat.fresh ? 0 : beat.frameTime)
        beat.fresh = false
        const dt = Law.seconds()
        if (dt > 0) beat.tick(dt)
    }
}
