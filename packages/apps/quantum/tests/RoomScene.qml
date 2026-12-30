import QtQuick
import "../shell/physics/Newton.js" as Newton
import "../apps/quantum"
import "play.js" as Play

// A whole window without the window. PLAY names what the user does in it, see tests/play.js.
Item {
    id: scene
    implicitWidth: 860
    implicitHeight: 560
    QtObject {
        id: app
        property Settings settings: Settings {}
        property var closed: []
        function save() {}
        function open(state) { stage.say("another window: " + JSON.stringify(state)) }
    }
    Room { id: room; anchors.fill: parent; app: app; active: true; onEmpty: stage.say("empty") }
    property var steps: Play.PLAYS[stage.play] || []
    function at(t) { while (steps.length && t >= steps[0][0]) steps.shift()[1](room, stage) }
    Component.onCompleted: { room.begin(null) }
}
