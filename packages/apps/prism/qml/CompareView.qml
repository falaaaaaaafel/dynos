pragma ComponentBehavior: Bound
import QtQuick
import Prism
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// Two pictures or pages: beside each other, one over the other with an edge that can be pulled, or only where they differ. They move
// and grow together.
FocusScope {
    id: view
    required property var look
    required property var space
    required property var folio
    required property double leaf
    required property var other
    required property double against
    property string mode: "beside"
    property real edge: 0.5
    readonly property real above: space.frame.barHeight + 48
    readonly property var a: (folio.version, folio.leafFacts(leaf))
    readonly property var b: (other.version, other.leafFacts(against))
    readonly property real roomW: (mode === "beside" ? (width - 3) / 2 : width)
    readonly property real roomH: height - above
    property real grown: 1                // times what fits
    readonly property real wide: Math.max(1, a.wide || 1)
    readonly property real high: Math.max(1, a.high || 1)
    readonly property real fit: Math.min((roomW - 32) / wide, (roomH - 32) / high, 1.5)
    readonly property real w: wide * fit * grown
    readonly property real h: high * fit * grown
    function zoomTo(g, px, py) { const n = Math.max(1, Math.min(40, g)), k = n / grown, x = glide.x + px, y = glide.y + py; grown = n; glide.put(x * k - px, y * k - py) }
    function end() { parent.end() } // qmllint disable
    Glide { id: glide; mostX: Math.max(0, view.w + 32 - view.roomW); mostY: Math.max(0, view.h + 32 - view.roomH) }
    onModeChanged: { grown = 1; glide.put(0, 0) }
    Keys.onEscapePressed: end()
    Keys.onPressed: e => { const i = { [Qt.Key_1]: "beside", [Qt.Key_2]: "slide", [Qt.Key_3]: "differ" }[e.key]; if (i && !(e.modifiers & (Qt.ControlModifier | Qt.MetaModifier))) { mode = i; e.accepted = true } else if (e.key === Qt.Key_Left || e.key === Qt.Key_Right) { edge = Math.max(0, Math.min(1, edge + (e.key === Qt.Key_Left ? -0.02 : 0.02))); e.accepted = true } }

    Rectangle { anchors.fill: parent; color: view.look.dark ? "#161618" : "#f4f4f6" }
    component Side: Item {                // one of the two, through a window
        id: side
        property var folio_: null
        property double leaf_: 0
        property real slack: 0            // the window begins this far into the picture
        clip: true
        SheetItem {
            x: Math.round(view.w + 32 <= view.roomW ? (view.roomW - view.w) / 2 : 16 - glide.x) - side.slack
            y: Math.round(view.h + 32 <= view.roomH ? (view.roomH - view.h) / 2 : 16 - glide.y)
            width: view.w
            height: view.h
            folio: side.folio_
            leaf: side.leaf_
            rev: { side.folio_.version; return side.folio_.revOf(side.leaf_) }
            view: Qt.rect(Math.max(0, -x), Math.max(0, -y), Math.min(width, side.width), Math.min(height, side.height))
        }
    }
    Item {
        id: stage
        y: view.above
        width: view.width
        height: view.roomH
        Side { visible: view.mode !== "differ"; width: view.roomW; height: parent.height; folio_: view.folio; leaf_: view.leaf }
        Side { visible: view.mode !== "differ"; x: view.mode === "beside" ? view.roomW + 3 : view.edge * view.width; slack: view.mode === "beside" ? 0 : x; width: view.mode === "beside" ? view.roomW : view.width - x; height: parent.height; folio_: view.other; leaf_: view.against }
        DiffItem { visible: view.mode === "differ"; x: Math.round(view.w + 32 <= view.roomW ? (view.roomW - view.w) / 2 : 16 - glide.x); y: Math.round(view.h + 32 <= view.roomH ? (view.roomH - view.h) / 2 : 16 - glide.y); width: view.w; height: view.h; folio: view.folio; leaf: view.leaf; other: view.other; against: view.against }
        Rectangle { visible: view.mode === "beside"; x: view.roomW; width: 3; height: parent.height; color: view.look.dark ? "#000000" : "#d8d8dc" }
        MouseArea {
            anchors.fill: parent
            property point last
            cursorShape: pressed ? Qt.ClosedHandCursor : Qt.OpenHandCursor
            onPressed: m => { view.forceActiveFocus(); glide.stop(); last = Qt.point(m.x, m.y) }
            onPositionChanged: m => { glide.follow(last.x - m.x, last.y - m.y); last = Qt.point(m.x, m.y) }
            onReleased: glide.letGo()
            onDoubleClicked: m => view.zoomTo(view.grown > 1.01 ? 1 : 1 / Math.max(0.01, view.fit), m.x % view.roomW, m.y)
        }
        WheelHandler {
            target: null
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            orientation: Qt.Vertical | Qt.Horizontal
            onWheel: e => { const p = e.pixelDelta.y || e.pixelDelta.x; if (e.modifiers & (Qt.ControlModifier | Qt.MetaModifier) || !p) view.zoomTo(view.grown * Math.pow(2, p ? e.pixelDelta.y / 200 : e.angleDelta.y / 480), e.x % view.roomW, e.y); else { glide.follow(-e.pixelDelta.x, -e.pixelDelta.y); still.restart() } }
        }
        Timer { id: still; interval: 90; onTriggered: glide.letGo() }
        PinchHandler { target: null; onScaleChanged: d => { if (active) view.zoomTo(view.grown * d, centroid.position.x % view.roomW, centroid.position.y) } }
        Item {                            // the edge between them
            visible: view.mode === "slide"
            x: view.edge * parent.width - 12
            width: 24
            height: parent.height
            Rectangle { anchors.horizontalCenter: parent.horizontalCenter; width: 2; height: parent.height; color: "#ffffff" }
            Rectangle { anchors.centerIn: parent; width: 32; height: 32; radius: 16; color: "#ffffff"; border { width: 1; color: Qt.rgba(0, 0, 0, 0.25) } Glyph { anchors.centerIn: parent; name: "arrow-left-right"; size: 16; color: "#1d1d1f" } }
            MouseArea { anchors.fill: parent; cursorShape: Qt.SplitHCursor; preventStealing: true; onPositionChanged: m => view.edge = Math.max(0, Math.min(1, mapToItem(stage, m.x, 0).x / stage.width)) }
        }
    }
    function others() { const all = []; for (let t = 0; t < space.tabs.count; ++t) { const f = space.tabs.get(t).folio, open = f === folio || f === other || space.tabs.count < 6; for (let i = 0; open && i < Math.min(f.count, 60); ++i) all.push({ id: t + ":" + i, label: (space.tabs.count > 1 ? f.title + (f.count > 1 ? ", " : "") : "") + (f.kind === "pdf" ? "page " + f.labelOf(i) : f.count > 1 || space.tabs.count < 2 ? f.data(f.index(i, 0), 262) : ""), checked: false }) } return all }
    function name(f, l) { const i = f.indexOf(l); return f.kind === "pdf" ? (f === folio && f === other ? "" : f.title + ", ") + "page " + f.labelOf(i) : f.data(f.index(i, 0), 262) || "" }
    Rectangle { y: view.space.frame.barHeight; width: parent.width; height: 48; color: view.look.dark ? "#1e1e20" : "#ffffff"; Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: view.look.line } }
    Item {
        y: view.space.frame.barHeight
        width: parent.width
        height: 48
        GlassButton { id: one; anchors { left: parent.left; leftMargin: 12; verticalCenter: parent.verticalCenter } width: Math.min(implicitWidth, (parent.width - 330) / 2); clip: true; visible: parent.width > 520; look: view.space.plain; text: view.name(view.folio, view.leaf); onClicked: { const p = mapToItem(null, 0, height + 6); view.space.popup(view.others(), p.x, p.y, id => { const [t, i] = id.split(":").map(Number); view.folio = view.space.tabs.get(t).folio; view.leaf = view.folio.leafAt(i) }) } }
        Segments { anchors.centerIn: parent; width: 264; look: view.look; items: [{ id: "beside", label: "Side by Side" }, { id: "slide", label: "Slider" }, { id: "differ", label: "Difference" }]; chosen: view.mode; onPicked: id => view.mode = id }
        GlassButton { anchors { right: done.left; rightMargin: 8; verticalCenter: parent.verticalCenter } width: Math.min(implicitWidth, (parent.width - 330) / 2 - 70); clip: true; visible: parent.width > 520; look: view.space.plain; text: view.name(view.other, view.against); onClicked: { const p = mapToItem(null, 0, height + 6); view.space.popup(view.others(), p.x, p.y, id => { const [t, i] = id.split(":").map(Number); view.other = view.space.tabs.get(t).folio; view.against = view.other.leafAt(i) }) } }
        GlassButton { id: done; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } look: view.space.plain; text: "Done"; accent: true; onClicked: view.end() }
    }
}
