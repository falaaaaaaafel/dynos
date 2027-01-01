import QtQuick
import QtQuick.Window
import "../../shell/physics/Newton.js" as Newton

Window {
    id: window
    required property var app
    property bool drop: false             // the one that comes from the top of the screen, for `--drop`
    property alias room: room
    property bool sure: false             // it may close although something runs in it

    title: drop ? "Drop-down Quantum" : room.title // the desktop knows it by this; Qt adds " — Quantum" to a title that does not end so
    width: drop ? Math.round(Screen.width * 0.72) : 860
    height: drop ? Math.round(Screen.height * 0.46) : 560
    minimumWidth: 340
    minimumHeight: 190
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    function learn() { Newton.world.gravity = desk.gravity; Newton.world.friction = desk.friction; Newton.world.amount = desk.amount }
    Connections { target: desk; function onChanged() { window.learn() } }
    readonly property rect solidPart: room.solidPart // the compositor makes no glass behind it
    onSolidPartChanged: desk.covers(window, solidPart)
    readonly property real pageCorner: room.inGlass ? room.corner : 0
    onPageCornerChanged: desk.cut(room.page, pageCorner)
    Component.onCompleted: {
        learn()
        desk.covers(window, solidPart)
        desk.cut(room.page, pageCorner)
        desk.offer(window, () => { room.servers = host.servers(); return JSON.stringify(room.menus) }, (id, value) => room.run(id, value))
        const s = desk.remembered("window", null)
        if (!drop && s && s.width >= minimumWidth && s.height >= minimumHeight) { width = s.width; height = s.height }
    }
    function toggle() {
        visible = !visible
        if (visible) { requestActivate(); room.begin(null) }
    }
    onClosing: close => {
        if (drop) { close.accepted = false; visible = false; return }
        if (!sure && room.busy().length) { close.accepted = false; return room.askToClose() }
        if (visibility === Window.Windowed) desk.remember("window", Qt.size(width, height))
        room.leave()
        app.forget(window)
        window.destroy(500)
    }

    Room {
        id: room
        anchors.fill: parent
        app: window.app
        window: window
        active: window.active
        full: window.visibility === Window.FullScreen
        drop: window.drop
        glass: !desk.solid && !full
        onEmpty: { window.sure = true; window.close() }
        onCloseWanted: sure => { window.sure = sure; window.close() }
        onZoom: all => window.visibility = window.visibility === Window.Windowed ? (all ? Window.FullScreen : Window.Maximized) : Window.Windowed
        onMoved: window.startSystemMove()
    }
}
