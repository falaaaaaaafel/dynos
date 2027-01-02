pragma ComponentBehavior: Bound
import QtQuick
import "../kit"
import "../look"
import "../mission"
import "Preview.js" as Law
import "Turn.js" as Turn

// The windows of one app as small pictures in a row, each with its title and a button that closes it. The pointer or the wheel chooses one.
Item {
    id: view
    required property var look
    property var windows: []              // [{ address, title, w, h, edge, active, full, handle, put, source, plate }], the last used first
    property real dots: Screen.devicePixelRatio // pixels in one of these lengths (WindowPicture.qml)
    property Component picture            // draws a window; it gets `handle`
    property real most: 1200              // how wide it may be
    property bool open: false
    property var from: null               // the icon, in the same parent
    property int at: -1                   // the chosen one
    property point hand: Qt.point(-1, -1) // where the pointer was last: a turn of the wheel tells of it too, and must not take its choice back
    function follow(index, where) { if (where.x !== hand.x || where.y !== hand.y) { hand = where; at = index } }
    signal picked(string address)
    signal closed(string address)
    signal wantedAll()

    readonly property var laid: Law.lay(windows, most)
    readonly property alias pane: sheet.pane
    readonly property alias there: sheet.there
    readonly property var lively: open && at >= 0 && at < windows.length ? windows[at].handle : null // only this one moves; the others are as they were when they came
    width: laid.width
    height: laid.height
    onWindowsChanged: if (at >= windows.length) at = windows.length - 1
    onOpenChanged: { at = windows.length === 1 ? 0 : -1; wheel.left = 0 }

    MorphPane {
        id: sheet
        width: view.width
        height: view.height
        look: view.look
        open: view.open
        contrast: 4.5
        Repeater {
            model: view.laid.cards.length
            Item {
                id: card
                required property int index
                readonly property var window: view.windows[index] || ({})
                readonly property var box: view.laid.cards[index] || ({ x: 0, width: 0, w: 0, h: 0 })
                readonly property bool chosen: view.at === index
                x: box.x
                y: Law.PAD
                width: box.width
                height: view.laid.height - 2 * Law.PAD
                Accessible.role: Accessible.Button
                Accessible.name: window.title || ""

                Rectangle { anchors.fill: parent; radius: 10; color: view.look.hover; visible: card.chosen }
                Glyph {
                    id: put
                    visible: card.window.put === true
                    x: 8
                    y: (Law.HEAD - height) / 2
                    size: 12
                    name: "arrow-down-to-line"
                    color: view.look.quiet
                }
                Text {
                    readonly property real start: put.visible ? 24 : 8
                    x: start
                    width: card.width - start - (card.chosen ? 28 : 8)
                    height: Law.HEAD
                    verticalAlignment: Text.AlignVCenter
                    elide: Text.ElideRight
                    textFormat: Text.PlainText
                    text: card.window.title || ""
                    color: view.look.text
                    font { family: view.look.font; pixelSize: 12; weight: card.window.active ? Font.DemiBold : Font.Normal }
                }
                WindowPicture {
                    id: small
                    x: (card.width - width) / 2
                    y: Law.HEAD + (view.laid.high - height) / 2
                    width: card.box.w
                    height: card.box.h
                    visible: loaded && card.window.handle !== null
                    look: view.look
                    picture: view.picture
                    handle: card.window.handle || null
                    wide: card.window.w || 100
                    high: card.window.h || 100
                    edge: card.window.edge || ({ side: 0, top: 0, bar: 0 })
                    title: card.window.title || ""
                    active: card.window.active === true
                    full: card.window.full === true
                    dots: view.dots
                }
                // No picture (yet): the app itself stands for it.
                AppIcon {
                    anchors.centerIn: small
                    visible: !small.visible
                    width: Math.min(56, small.height * 0.6)
                    height: width
                    sharp: 128
                    dark: view.look.dark
                    source: card.window.source || ""
                    plate: card.window.plate !== false
                }
                HoverHandler { onPointChanged: if (hovered) view.follow(card.index, point.scenePosition) }
                TapHandler { acceptedButtons: Qt.LeftButton; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: view.picked((view.windows[view.at] || card.window).address) }
                TapHandler { acceptedButtons: Qt.MiddleButton; gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: view.closed(card.window.address) }
                Rectangle {
                    visible: card.chosen
                    x: card.width - width - 5
                    y: (Law.HEAD - height) / 2
                    width: 18
                    height: 18
                    radius: 9
                    color: shut.hovered ? "#ff5f57" : view.look.hover
                    Accessible.role: Accessible.Button
                    Accessible.name: "Close"
                    Glyph { anchors.centerIn: parent; size: 10; line: 3; name: "x"; color: shut.hovered ? "#ffffff" : view.look.text }
                    HoverHandler { id: shut }
                    TapHandler { gesturePolicy: TapHandler.ReleaseWithinBounds; onTapped: view.closed(card.window.address) }
                }
            }
        }
        // What there was no room for: all of them, in Mission Control.
        Item {
            visible: view.laid.rest !== null
            x: view.laid.rest ? view.laid.rest.x : 0
            y: Law.PAD
            width: view.laid.rest ? view.laid.rest.width : 0
            height: view.laid.height - 2 * Law.PAD
            Rectangle { anchors.fill: parent; radius: 10; color: view.look.hover; visible: others.hovered }
            Text {
                anchors.centerIn: parent
                text: view.laid.rest ? view.laid.rest.count + " more" : ""
                color: view.look.text
                font { family: view.look.font; pixelSize: 13 }
            }
            HoverHandler { id: others; onHoveredChanged: if (hovered) view.at = -1 }
            TapHandler { onTapped: view.wantedAll() }
        }
        WheelHandler {
            id: wheel
            property real left: 0
            acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
            onWheel: e => {
                const now = Turn.turned(left, e.angleDelta.y || e.angleDelta.x)
                left = now.rest
                if (now.steps) view.at = Law.chosen(view.at, -now.steps, view.laid.cards.length)
            }
        }
    }
    onFromChanged: if (from) sheet.outOf(Qt.rect(from.x - x, from.y - y, from.width, from.height))
}
