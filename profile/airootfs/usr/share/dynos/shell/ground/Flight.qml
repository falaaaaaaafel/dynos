import QtQuick
import "../physics"

// The way of one thing on the desktop from where it is to another place: straight, and as long as `size` says (GroundView.reach). `part` goes from 0 to 1 on the way, for what else changes with it.
QtObject {
    id: flight
    readonly property real x: across.value
    readonly property real y: down.value
    readonly property real part: way.value
    readonly property bool moving: across.moving || down.moving || way.moving
    property Body across: Body {}
    property Body down: Body {}
    property Body way: Body { fine: 0.002; goal: 1 }

    function put(x, y) { across.jump(x); down.jump(y); way.jump(1) }
    // `anew`: the way begins here, whatever was on its way before.
    function go(x, y, size, anew) {
        if (!anew && !moving && across.goal === x && down.goal === y) return
        if (anew) way.jump(0)
        for (const body of [across, down, way]) body.size = size  // the same for all three, or it would not be straight
        across.goal = x
        down.goal = y
        way.goal = 1
        for (const body of [across, down, way]) body.go()
    }
}
