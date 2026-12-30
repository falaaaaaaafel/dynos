pragma ComponentBehavior: Bound
import QtQuick

// A rectangle on the picture that can be moved and pulled: the crop, or a part that is blurred. Everything is a share of the
// picture. `ratio`: width / height in shares; 0: free.
Item {
    id: frame
    required property var look
    property rect box: Qt.rect(0, 0, 1, 1)
    property real ratio: 0
    property bool thirds: false
    property bool dims: false
    property real least: 0.04
    signal begun()
    signal pulled(rect box)
    signal ended()

    readonly property real x0: box.x * width
    readonly property real y0: box.y * height
    readonly property real w0: box.width * width
    readonly property real h0: box.height * height

    function clamp(v, low, high) { return Math.max(low, Math.min(high, v)) }
    function move(from, dx, dy) { pulled(Qt.rect(clamp(from.x + dx, 0, 1 - from.width), clamp(from.y + dy, 0, 1 - from.height), from.width, from.height)) }
    // `sx`, `sy`: which side is held: −1, 0, 1. The opposite one stays where it is.
    function pull(from, sx, sy, dx, dy) {
        let l = from.x, t = from.y, r = from.x + from.width, b = from.y + from.height
        if (sx < 0) l = clamp(l + dx, 0, r - least); else if (sx > 0) r = clamp(r + dx, l + least, 1)
        if (sy < 0) t = clamp(t + dy, 0, b - least); else if (sy > 0) b = clamp(b + dy, t + least, 1)
        if (ratio > 0) {
            let w = r - l, h = b - t
            if (sx !== 0) h = w / ratio; else w = h * ratio
            const roomX = sx < 0 ? r : sx > 0 ? 1 - l : 2 * Math.min((l + r) / 2, 1 - (l + r) / 2), roomY = sy < 0 ? b : sy > 0 ? 1 - t : 2 * Math.min((t + b) / 2, 1 - (t + b) / 2)
            const fits = Math.min(1, roomX / w, roomY / h)
            w *= fits; h *= fits
            if (sx < 0) l = r - w; else if (sx > 0) r = l + w; else { const m = (l + r) / 2; l = m - w / 2; r = m + w / 2 }
            if (sy < 0) t = b - h; else if (sy > 0) b = t + h; else { const m = (t + b) / 2; t = m - h / 2; b = m + h / 2 }
        }
        pulled(Qt.rect(l, t, r - l, b - t))
    }

    component Shade: Rectangle { visible: frame.dims; color: Qt.rgba(0, 0, 0, 0.55) }
    Shade { width: parent.width; height: frame.y0 }
    Shade { y: frame.y0 + frame.h0; width: parent.width; height: parent.height - y }
    Shade { y: frame.y0; width: frame.x0; height: frame.h0 }
    Shade { x: frame.x0 + frame.w0; y: frame.y0; width: parent.width - x; height: frame.h0 }

    Rectangle {
        x: frame.x0
        y: frame.y0
        width: frame.w0
        height: frame.h0
        color: "transparent"
        border { width: 1.5; color: "#ffffff" }
        activeFocusOnTab: true
        Accessible.role: Accessible.Pane
        Accessible.name: frame.thirds ? "Crop" : "Blurred part"
        Keys.onPressed: e => {            // with the arrow keys, by a hundredth
            const d = { [Qt.Key_Left]: [-0.01, 0], [Qt.Key_Right]: [0.01, 0], [Qt.Key_Up]: [0, -0.01], [Qt.Key_Down]: [0, 0.01] }[e.key]
            if (!d) return
            e.accepted = true
            frame.begun()
            if (e.modifiers & Qt.ShiftModifier) frame.pull(frame.box, 1, 1, d[0], d[1]); else frame.move(frame.box, d[0], d[1])
            frame.ended()
        }
        Repeater { model: frame.thirds ? 2 : 0; Rectangle { required property int index; x: Math.round(parent.width * (index + 1) / 3); width: 1; height: parent.height; color: Qt.rgba(1, 1, 1, 0.35) } }
        Repeater { model: frame.thirds ? 2 : 0; Rectangle { required property int index; y: Math.round(parent.height * (index + 1) / 3); height: 1; width: parent.width; color: Qt.rgba(1, 1, 1, 0.35) } }
        HoverHandler { cursorShape: Qt.SizeAllCursor }
        DragHandler {
            target: null
            property rect from
            onActiveChanged: if (active) { from = frame.box; frame.begun() } else frame.ended()
            onActiveTranslationChanged: if (active) frame.move(from, activeTranslation.x / frame.width, activeTranslation.y / frame.height)
        }
    }
    Repeater {
        model: [[-1, -1], [0, -1], [1, -1], [1, 0], [1, 1], [0, 1], [-1, 1], [-1, 0]]
        Item {
            id: grip
            required property var modelData
            readonly property int sx: modelData[0]
            readonly property int sy: modelData[1]
            x: frame.x0 + frame.w0 * (sx + 1) / 2 - width / 2
            y: frame.y0 + frame.h0 * (sy + 1) / 2 - height / 2
            width: 26
            height: 26
            Rectangle { anchors.centerIn: parent; width: grip.sx === 0 ? 22 : 9; height: grip.sy === 0 ? 22 : 9; radius: 4.5; color: "#ffffff"; border { width: 0.5; color: Qt.rgba(0, 0, 0, 0.4) } }
            HoverHandler { cursorShape: grip.sx === 0 ? Qt.SizeVerCursor : grip.sy === 0 ? Qt.SizeHorCursor : grip.sx === grip.sy ? Qt.SizeFDiagCursor : Qt.SizeBDiagCursor }
            DragHandler {
                target: null
                property rect from
                onActiveChanged: if (active) { from = frame.box; frame.begun() } else frame.ended()
                onActiveTranslationChanged: if (active) frame.pull(from, grip.sx, grip.sy, activeTranslation.x / frame.width, activeTranslation.y / frame.height)
            }
        }
    }
}
