import QtQuick
import "../look"
import "../look/Corner.js" as Corner
import "../look/EdgeFade.js" as EdgeFade

// What a window of dynOS looks like: a light sidebar from edge to edge with the three lights on it, and controls of
// glass that float above the content. Put it into a Window and give it `sidebar`, `tools` and `content`.
// The content goes on below the bar, so leave `barHeight` free above its first line (topMargin of a list).
// What lies on glass needs to know what is behind it: controls in the bar take `barLook`, menus over the window
// `sheetLook`. The content itself takes `look` and has no glass.
// With `glass` the whole window is one pane that the compositor lays behind it, and its bright, bent edge goes all the way round.
// The sidebar and the bar are nothing but that glass. The page is a sheet of paper that lies in the glass: RIM of it stays
// free at every side, and its corners share their centre with those of the window. `solidPart` says where the paper is, so that no
// glass is made behind it. Who can cut round corners out of a picture (packages/apps/common/Cut.hpp) does it with `page`.
Item {
    id: frame
    required property var look
    property bool active: true
    property bool full: false
    property bool glass: false
    property bool bare: false             // no sheet of paper: everything lies on the glass, as in a small tool
    readonly property bool papered: glass && !bare
    readonly property real rim: papered ? Corner.RIM : 0
    readonly property real pageCorner: papered ? Corner.inside(Corner.ofWindow(Math.min(width, height)), rim) : 0
    readonly property Item page: port
    readonly property rect solidPart: glass && bare ? Qt.rect(0, 0, 0, 0) : glass ? Qt.rect(port.x, port.y + Math.ceil(pageCorner), port.width, Math.max(0, port.height - 2 * Math.ceil(pageCorner))) : Qt.rect(0, 0, width, height)
    property string title: ""
    property string subtitle: ""
    property real sideWidth: 210
    property bool sideShown: true
    property real barHeight: Corner.BAR
    property alias sidebar: side.data
    property alias tools: tools.data      // right of the title
    property alias leading: leading.data  // left of it, for example Back and Forward
    property alias beside: beside.data    // over the sidebar, at its end: what the sidebar shows
    default property alias content: body.data
    readonly property Look barLook: Look { dark: frame.look.dark; accent: frame.look.accent; solid: frame.look.solid; ground: frame.glass ? null : strip; inlaid: frame.glass; bar: true }
    readonly property Look sheetLook: Look { dark: frame.look.dark; accent: frame.look.accent; solid: frame.look.solid; ground: whole }
    property bool sheets: false           // a menu is open over the window: only then its picture is taken
    readonly property color paper: glass && bare ? "transparent" : look.paper
    signal close()
    signal minimize()
    signal zoom(bool full)
    signal moved()                        // the user takes the window by its bar: Window.startSystemMove()

    Item {
        id: back
        clip: true
        anchors.fill: parent
        Item {                            // on glass the page ends at the bar: what has gone on below it is only in the blur
            id: port
            clip: true
            x: Math.max(drawer.x + drawer.width, frame.rim)
            y: frame.glass ? frame.barHeight : 0
            width: Math.max(0, back.width - x - frame.rim)
            height: Math.max(0, back.height - y - frame.rim)
            Rectangle { anchors.fill: parent; color: frame.paper }
            Item { id: body; clip: true; y: -port.y; width: port.width; height: port.y + port.height }
        }
        ShaderEffectSource { id: under; width: body.width; height: frame.barHeight; visible: false; smooth: true; sourceItem: body; sourceRect: Qt.rect(0, 0, width, height) }
        EdgeBlur {                        // what scrolls below the title blurs, so the title can be read. Over a sheet in glass nothing scrolls
            x: port.x
            width: port.width
            height: frame.glass ? 0 : frame.barHeight
            source: under
            start: height
            full: height
            frost: EdgeFade.WORDS
            paper: frame.paper
        }

        Rectangle {                           // the sidebar slides away as a drawer
            id: drawer
            width: frame.sideWidth
            height: parent.height
            x: frame.sideShown ? 0 : -width
            Behavior on x { SpringAnimation { spring: 5; damping: 0.45; mass: 1; epsilon: 0.3 } }
            color: frame.glass ? "transparent" : frame.look.dark ? "#29292c" : "#f2f2f5"
            Rectangle { visible: !frame.glass; anchors { right: parent.right; top: parent.top; bottom: parent.bottom } width: 1; color: frame.look.line } // on glass the sheet has an edge of its own
            Item { id: side; anchors { fill: parent; topMargin: frame.barHeight; leftMargin: frame.glass ? 12 : 8; rightMargin: 9; bottomMargin: frame.glass ? Corner.RIM : 8 } }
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
        readonly property real free: lights.x + lights.width + Corner.SIDE
        Row { id: beside; x: Math.max(drawer.x + drawer.width - width - Corner.RIM, bar.free); spacing: 8; anchors.verticalCenter: parent.verticalCenter }
        Row { id: leading; x: Math.max(drawer.x + drawer.width + Corner.RIM, beside.width ? beside.x + beside.width + Corner.RIM : bar.free); spacing: 8; anchors.verticalCenter: parent.verticalCenter }
        Column {
            anchors { left: leading.right; leftMargin: leading.width ? 12 : frame.sideShown ? Corner.PLATE : 0; right: tools.left; rightMargin: 10; verticalCenter: parent.verticalCenter }
            Text { width: parent.width; textFormat: Text.PlainText; text: frame.title; elide: Text.ElideRight; color: frame.look.text; opacity: frame.active ? 1 : 0.5; font { family: frame.look.font; pixelSize: 15; weight: Font.DemiBold } }
            Text { width: parent.width; visible: text !== ""; textFormat: Text.PlainText; text: frame.subtitle; elide: Text.ElideRight; color: frame.look.quiet; font { family: frame.look.font; pixelSize: 11 } }
        }
        Row { id: tools; anchors { right: parent.right; rightMargin: Corner.RIM; verticalCenter: parent.verticalCenter } spacing: 8 }
    }
}
