import QtQuick
import "Newton.js" as Newton

// One thing on a spring. Give it a `goal`, read its `value`. A new goal on the way keeps the speed it has, and a
// `kick` adds to it.
QtObject {
    id: body

    property real goal: 0
    property real value: 0
    property real speed: 0
    property real size: 56                 // how large the thing is that moves: large ones are slower
    property var material: Newton.GLASS
    property real fine: 0.05               // nearer than this is there
    readonly property bool moving: clock.running

    property bool ready: false
    property var start: ({ x: 0, v: 0, t: 0 })

    function jump(to) {
        body.ready = true                  // whoever made it may say where it begins before it is complete itself, and that counts
        clock.stop()
        body.goal = to
        clock.stop()
        body.value = to
        body.speed = 0
    }

    function kick(by) {
        body.speed += by
        body.go()
    }

    function go() {
        body.start = { x: body.value - body.goal, v: body.speed, t: 0 }
        if (Math.abs(body.start.x) > body.fine || Math.abs(body.speed) > body.fine)
            clock.start()
        else { // near enough: it is there, not almost
            clock.stop()
            body.value = body.goal
            body.speed = 0
        }
    }

    onGoalChanged: if (body.ready) body.go(); else body.value = body.goal
    Component.onCompleted: {
        if (!body.ready)
            body.value = body.goal
        body.ready = true
    }

    property Beat clock: Beat {
        id: clock
        onTick: dt => {
            body.start.t += dt
            const spring = Newton.springOf(body.size, body.material)
            const now = Newton.springAt(spring, body.start.x, body.start.v, body.start.t)
            if (Math.abs(now.x) < body.fine && Math.abs(now.v) < body.fine * spring.omega) {
                clock.stop()
                body.value = body.goal
                body.speed = 0
            } else {
                body.value = body.goal + now.x
                body.speed = now.v
            }
        }
    }
}
