import QtQuick
import "../shell/kit"
import "../shell/look"
import "../shell/look/Corner.js" as Corner

// AirDrop: nobody yet, somebody nearby in every state, and when it cannot be.
Rectangle {
    id: scene
    implicitWidth: 1010
    implicitHeight: 600
    color: "#8d99a8"
    function at(t) { goes = Math.min(0.95, t / 3) }
    property real goes: 0
    Look { id: light; dark: false; solid: true }
    Look { id: night; dark: true; solid: true }
    component Board: Rectangle {
        property var look
        default property alias inside: room.data
        width: 440
        height: 252
        radius: Corner.around(16, 8)
        color: look.dark ? "#26282c" : "#f4f5f7"
        Item { id: room; anchors.fill: parent }
        GlassButton { anchors { right: parent.right; rightMargin: 20; bottom: parent.bottom; bottomMargin: 16 } look: parent.look; text: "Done"; accent: true }
    }
    readonly property var crowd: [{ id: "1", name: "Anna’s iPhone" }, { id: "2", name: "MacBook Air" }, { id: "3", name: "Studio iPad" }, { id: "4", name: "Ben" }]
    readonly property var steps: ({ "1": { state: "goes", part: goes, text: "Sending…" }, "2": { state: "done", part: 1, text: "Sent" }, "3": { state: "waits", part: 0, text: "Waiting…" }, "4": { state: "no", part: 0, text: "Declined" } })
    Board { x: 40; y: 30; look: light; Nearby { look: light; things: "holiday.jpg"; people: scene.crowd; steps: scene.steps } }
    Board { x: 530; y: 30; look: night; Nearby { look: night; things: "3 items"; people: scene.crowd; steps: scene.steps; wrong: "No answer. Set AirDrop there to Everyone for 10 Minutes, keep its screen on, and try again." } }
    Board { x: 40; y: 318; look: light; Nearby { look: light; things: "holiday.jpg"; alone: true } }
    Board { x: 530; y: 318; look: night; Nearby { look: night; things: "holiday.jpg"; wrong: "Bluetooth is off." } }
}
