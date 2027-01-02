import QtQuick
import QtQuick.Window
import "../look"
import "../physics/Newton.js" as Newton

// The window of an app: AppFrame with what a real window needs around it. `desk` comes from packages/apps/common.
// Sizes and places are kept for the next time.
Window {
    id: window
    property Look look: Look { dark: desk.dark; accent: desk.accent; solid: desk.solid }
    property alias frame: frame
    property bool glass: !look.solid && visibility !== Window.FullScreen // the sidebar and the bar
    property alias tools: frame.tools
    property alias leading: frame.leading
    property alias beside: frame.beside
    property alias sidebar: frame.sidebar
    property alias heading: frame.title
    property alias subtitle: frame.subtitle
    default property alias content: frame.content
    property string keeps: "window"       // the name its size is kept under; "": not at all

    title: heading
    visible: true
    color: "transparent"
    flags: Qt.Window | Qt.FramelessWindowHint

    function learn() { Newton.world.gravity = desk.gravity; Newton.world.friction = desk.friction; Newton.world.amount = desk.amount; if (desk.tempo) Newton.world.tempo = desk.tempo } // an app from before the tempo has none
    Connections { target: desk; function onChanged() { window.learn() } }
    // The compositor makes no glass behind what is solid. An app from before the glass cannot say it.
    readonly property rect solidPart: frame.solidPart
    onSolidPartChanged: if (desk.covers) desk.covers(window, solidPart)
    readonly property real pageCorner: frame.pageCorner
    onPageCornerChanged: if (desk.cut) desk.cut(frame.page, pageCorner)
    Component.onCompleted: {
        learn()
        if (desk.covers) desk.covers(window, solidPart)
        if (desk.cut) desk.cut(frame.page, pageCorner)
        const s = keeps ? desk.remembered(keeps, null) : null
        if (s && s.width >= minimumWidth && s.height >= minimumHeight) { width = s.width; height = s.height }
    }
    onClosing: if (keeps && visibility === Window.Windowed) desk.remember(keeps, Qt.size(width, height))

    AppFrame {
        id: frame
        anchors.fill: parent
        look: window.look
        glass: window.glass
        active: window.active
        full: window.visibility === Window.FullScreen
        onClose: window.close()
        onMinimize: desk.minimize()
        onZoom: all => window.visibility = window.visibility === Window.Windowed ? (all ? Window.FullScreen : Window.Maximized) : Window.Windowed
        onMoved: window.startSystemMove()
    }
}
