import QtQuick

// The load of a pane as the heat of a gas behind its text: at rest it drifts, with one processor busy it is four times
// as hot, and so twice as fast.
Item {
    id: heat
    property bool active: false
    property real load: 0
    property color tint: "#ffffff"
    readonly property real temperature: 1 + 3 * load
    readonly property bool moves: active && Qt.application.state === Qt.ApplicationActive
    property real warmth: temperature     // it takes a while to warm up, where someone sees it: the load changes every second
    Behavior on warmth { enabled: heat.moves; NumberAnimation { duration: 800 } }

    Loader {
        anchors.fill: parent
        active: heat.active
        sourceComponent: ShaderEffect {
            id: gas
            readonly property real count: Math.max(20, Math.min(140, Math.round(width * height / 5000)))
            readonly property real size: 1.5
            readonly property size room: Qt.size(width, height)
            property color tint: Qt.alpha(heat.tint, 0.22)
            property real way: 0
            mesh: GridMesh { resolution: Qt.size(2 * gas.count - 1, 1) }
            vertexShader: Qt.resolvedUrl("heat.vert.qsb")
            fragmentShader: Qt.resolvedUrl("heat.frag.qsb")
            FrameAnimation { running: heat.moves; onTriggered: gas.way += 14 * Math.sqrt(heat.warmth) * Math.min(frameTime, 0.05) }
        }
    }
}
