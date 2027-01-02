import QtQuick
import "../../shell/look"

// Something that lies on the film from one time to another: a title or a blurred part. It is moved, and pulled at its ends.
Rectangle {
    id: bar
    required property var look
    required property real pace           // pixels per second
    required property real from
    required property real to
    required property real length
    property string glyph: ""
    property string text: ""
    property bool chosen: false
    signal picked()
    signal begun()
    signal moved(real from, real to)
    signal ended()

    x: from * pace
    width: Math.max(10, (to - from) * pace)
    height: 18
    radius: 5
    color: chosen ? look.accent : Qt.alpha(look.text, 0.18)
    Accessible.role: Accessible.Button
    Accessible.name: text
    Glyph { id: sign; x: 5; anchors.verticalCenter: parent.verticalCenter; visible: bar.width > 90 || bar.width > 24 && bar.width <= 44; name: bar.glyph; size: 12; color: bar.chosen ? "#ffffff" : bar.look.text }
    Text { anchors { left: sign.visible ? sign.right : parent.left; leftMargin: sign.visible ? 4 : 7; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } visible: bar.width > 44; elide: Text.ElideRight; textFormat: Text.PlainText; text: bar.text.replace(/\n/g, " "); color: bar.chosen ? "#ffffff" : bar.look.text; font { family: bar.look.font; pixelSize: 11 } }
    MouseArea {
        anchors.fill: parent
        preventStealing: true
        hoverEnabled: true
        property int side: 0              // −1: its beginning, 1: its end, 0: all of it
        property real taken: 0
        property real a: 0
        property real b: 0
        function sideOf(x) { const reach = Math.min(8, width / 4); return x < reach ? -1 : x > width - reach ? 1 : 0 }
        cursorShape: sideOf(mouseX) === 0 ? Qt.OpenHandCursor : Qt.SizeHorCursor
        onPressed: m => { side = sideOf(m.x); taken = mapToItem(bar.parent, m.x, 0).x; a = bar.from; b = bar.to; bar.picked(); bar.begun() }
        onPositionChanged: m => {
            if (!pressed) return
            const by = (mapToItem(bar.parent, m.x, 0).x - taken) / bar.pace
            if (side < 0) bar.moved(Math.max(0, Math.min(b - 0.1, a + by)), b)
            else if (side > 0) bar.moved(a, Math.min(bar.length, Math.max(a + 0.1, b + by)))
            else { const to = Math.max(0, Math.min(bar.length - (b - a), a + by)); bar.moved(to, to + b - a) }
        }
        onReleased: bar.ended()
        onCanceled: bar.ended()
    }
}
