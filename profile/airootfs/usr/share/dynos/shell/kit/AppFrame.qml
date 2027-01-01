import QtQuick
import "../look"
import "../look/Corner.js" as Corner
import "../look/EdgeFade.js" as EdgeFade

// What a window of dynOS looks like: a light sidebar from edge to edge with the three lights on it, and controls of
// glass that float above the content. Put it into a Window and give it `sidebar`, `tools` and `content`.
// The content goes on below the bar, so leave `barHeight` free above its first line (topMargin of a list).
// What lies on glass needs to know what is behind it: controls in the bar take `barLook`, menus over the window
// `sheetLook`. The content itself takes `look` and has no glass.
// With `glass` the sidebar and the bar are of the glass that the compositor lays behind the window: here they are only a
// breath of colour on it. The page is paper, and `solidPart` says where, so that no glass is made behind it. It ends above the
// round corners: beside them the glass can be seen, so it has to be there.
Item {
    id: frame
    required property var look
    property bool active: true
    property bool full: false
    property bool glass: false
    readonly property rect solidPart: glass ? Qt.rect(drawer.x + drawer.width, barHeight, width - drawer.x - drawer.width, height - barHeight - Math.ceil(Corner.ofWindow(Math.min(width, height))) - 2) : Qt.rect(0, 0, width, height)
    property string title: ""
    property string subtitle: ""
    property real sideWidth: 210
    property bool sideShown: true
    property real barHeight: Corner.BAR
    property alias sidebar: side.data
    property alias tools: tools.data      // right of the title
    property alias leading: leading.data  // left of it, for example Back and Forward
    default property alias content: body.data
    readonly property Look barLook: Look { dark: frame.look.dark; accent: frame.look.accent; solid: frame.look.solid; ground: strip }
    readonly property Look sheetLook: Look { dark: frame.look.dark; accent: frame.look.accent; solid: frame.look.solid; ground: whole }
    property bool sheets: false           // a menu is open over the window: only then its picture is taken
    readonly property color paper: look.paper
    readonly property real veil: 0.4      // how much of its own colour lies on the glass
    signal close()
    signal minimize()
    signal zoom(bool full)
    signal moved()                        // the user takes the window by its bar: Window.startSystemMove()

    Item {
        id: back
        clip: true
        anchors.fill: parent
        Rectangle { visible: frame.glass; anchors { left: drawer.right; right: parent.right } height: frame.barHeight; color: Qt.alpha(frame.paper, frame.veil) }
        Item {                            // on glass the page ends at the bar: what has gone on below it is only in the blur
            id: port
            clip: true
            anchors { left: drawer.right; right: parent.right; top: parent.top; topMargin: frame.glass ? frame.barHeight : 0; bottom: parent.bottom }
            Rectangle { anchors.fill: parent; color: frame.paper }
            Item { id: body; clip: true; y: -port.y; width: port.width; height: back.height }
        }
        ShaderEffectSource { id: under; width: body.width; height: frame.barHeight; visible: false; smooth: true; sourceItem: body; sourceRect: Qt.rect(0, 0, width, height) }
        EdgeBlur {                        // what scrolls below the title blurs, so the title can be read
            anchors { left: drawer.right; right: parent.right; top: parent.top }
            height: frame.barHeight
            source: under
            start: height
            full: height
            frost: EdgeFade.WORDS
            paper: frame.glass ? "transparent" : frame.paper
        }

        Rectangle {                           // the sidebar slides away as a drawer
            id: drawer
            width: frame.sideWidth
            height: parent.height
            x: frame.sideShown ? 0 : -width
            Behavior on x { SpringAnimation { spring: 5; damping: 0.45; mass: 1; epsilon: 0.3 } }
            color: Qt.alpha(frame.look.dark ? "#29292c" : "#f2f2f5", frame.glass ? frame.veil : 1)
            Rectangle { anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 1; color: frame.look.line }
            Item { id: side; anchors { fill: parent; topMargin: frame.barHeight; leftMargin: 8; rightMargin: 9; bottomMargin: 8 } }
        }
    }
    GlassGround { id: strip; of: back; area: Qt.rect(0, 0, back.width, frame.barHeight + 40) }
    GlassGround { id: whole; of: back; live: frame.sheets }

    Item {
        id: bar
        width: parent.width
        height: frame.barHeight
        DragHandler { target: null; onActiveChanged: if (active) frame.moved() }
        TapHandler { onDoubleTapped: frame.zoom(false) }
        TrafficLights {
            id: lights
            x: Corner.SIDE
            anchors.verticalCenter: parent.verticalCenter
            active: frame.active
            full: frame.full
            onClose: frame.close()
            onMinimize: frame.minimize()
            onZoom: f => frame.zoom(f)
        }
        Row { id: leading; x: Math.max(drawer.x + drawer.width + 12, lights.x + lights.width + Corner.SIDE); spacing: 8; anchors.verticalCenter: parent.verticalCenter }
        Column {
            anchors { left: leading.right; leftMargin: leading.width ? 12 : 0; right: tools.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            Text { width: parent.width; text: frame.title; elide: Text.ElideRight; color: frame.look.text; opacity: frame.active ? 1 : 0.5; font { family: frame.look.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { width: parent.width; visible: text !== ""; text: frame.subtitle; elide: Text.ElideRight; color: frame.look.quiet; font { family: frame.look.font; pixelSize: 11 } }
        }
        Row { id: tools; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } spacing: 8 }
    }
}
