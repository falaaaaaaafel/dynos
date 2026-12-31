pragma ComponentBehavior: Bound
import QtQuick
import "../look"
import "../physics"
import "../physics/Newton.js" as Newton
import "../look/Corner.js" as Corner
import "Spread.js" as Spread

// Mission Control, the windows of one app, and the empty desktop. It lies over everything and begins with pictures of
// the windows exactly where they are; each then moves on a spring of its own, a large one more slowly than a small one.
// While fingers are on the trackpad they lead (`hold`), and when they leave, the windows go on with their speed.
Item {
    id: mission
    required property var look
    property var windows: []              // [{ address, title, x, y, w, h, edge, active, full, source, plate, handle, desktop }], the last used first; `edge`: WindowPicture.qml
    property var desktops: []             // [{ id, name }]
    property int desktop: 1
    property string mode: "all"           // all | app | desktop
    property url wallpaper: ""
    property Component picture            // draws a window; it gets `handle`
    property Component ground: null       // what lies on the desktop
    readonly property bool there: held > 0.001 || shown || moving > 0
    property bool shown: false
    property real held: -1
    property int moving: 0
    signal picked(string address)
    signal desktopPicked(int id)
    signal desktopWanted()
    signal carriedTo(string address, int id)
    signal finished()                     // everything is back in its place
    signal go(real goal, real speed)

    readonly property var mine: windows.filter(w => w.desktop === desktop)
    readonly property real above: mode === "all" ? 176 : 60
    readonly property var places: mode === "desktop" ? Spread.aside(mine, { x: 0, y: 0, w: width, h: height }, 14)
        : Spread.spread(mine, { x: 60, y: above, w: width - 120, h: height - above - 110 }, 34)
    property string over: ""
    onThereChanged: if (!there) finished()

    function hold(amount) { held = Math.max(0, Math.min(1.06, amount)) }
    function open(speed) { shown = true; let_(1, speed || 0) }
    function close(speed) { shown = false; let_(0, speed || 0) }
    function let_(goal, speed) { go(goal, speed); held = -1 }

    Body { id: veil; size: 300; fine: 0.002; Component.onCompleted: jump(0) }
    onGo: (goal, speed) => { if (held >= 0) veil.jump(Math.min(1, held)); veil.goal = goal; veil.kick(speed) }
    readonly property real amount: held >= 0 ? Math.min(1, held) : veil.value

    Item {
        id: back
        anchors.fill: parent
        visible: mission.there
        // Without a size Qt reads the whole of it, and a closed panel has none: 16 MB for nothing.
        Image { anchors.fill: parent; source: mission.there && mission.width > 0 && mission.height > 0 ? mission.wallpaper : ""; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(mission.width, mission.height) }
        Rectangle { anchors.fill: parent; color: "#000000"; opacity: mission.mode === "desktop" ? 0 : 0.22 * mission.amount }
        TapHandler { onTapped: mission.close() }
        // It stays when the windows go aside, and makes way for them otherwise.
        Loader { anchors.fill: parent; active: mission.there; sourceComponent: mission.ground; enabled: mission.mode === "desktop" && mission.shown; opacity: mission.mode === "desktop" ? 1 : Math.max(0, 1 - 1.6 * mission.amount) }
    }

    // ---- the desktops -------------------------------------------------------------------------
    Item {
        id: strip
        visible: mission.there && mission.mode === "all"
        width: parent.width
        height: 150
        y: -height * (1 - mission.amount)
        Row {
            id: chips
            anchors.horizontalCenter: parent.horizontalCenter
            y: 40
            spacing: 22
            Repeater {
                id: all
                model: mission.desktops
                Column {
                    id: chip
                    required property var modelData
                    readonly property bool now: modelData.id === mission.desktop
                    readonly property real part: view.width / mission.width
                    spacing: 6
                    Item {
                        id: view
                        height: 82
                        width: height * mission.width / Math.max(1, mission.height)
                        Body { id: catches; size: 80; material: Newton.RUBBER; fine: 0.001; goal: mission.target === chip.modelData.id ? 0.08 : 0 }
                        scale: 1 + catches.value
                        Image { id: small; anchors.fill: parent; source: mission.wallpaper; fillMode: Image.PreserveAspectCrop; sourceSize: Qt.size(280, 180) }
                        Repeater {
                            model: mission.windows.filter(w => w.desktop === chip.modelData.id).reverse()
                            Rectangle {
                                required property var modelData
                                x: modelData.x * chip.part
                                y: modelData.y * chip.part
                                width: Math.max(6, modelData.w * chip.part)
                                height: Math.max(5, modelData.h * chip.part)
                                radius: 2.5
                                color: mission.look.dark ? "#2c2c2e" : "#f4f4f6"
                                border { width: 0.5; color: mission.look.line }
                                AppIcon { anchors.centerIn: parent; width: Math.min(24, parent.width * 0.7, parent.height * 0.8); height: width; source: parent.modelData.source; plate: parent.modelData.plate; dark: mission.look.dark; sharp: 48 }
                            }
                        }
                        Rectangle { anchors { fill: parent; margins: -3 } color: "transparent"; radius: Corner.around(4, 3); border { width: 3; color: chip.now ? mission.look.accent : mission.target === chip.modelData.id ? "#ffffff" : "transparent" } }
                        TapHandler { onTapped: { mission.desktopPicked(chip.modelData.id); mission.close() } }
                    }
                    Text { anchors.horizontalCenter: parent.horizontalCenter; text: chip.modelData.name; color: "#ffffff"; style: Text.Raised; styleColor: Qt.rgba(0, 0, 0, 0.4); font { family: mission.look.font; pixelSize: 12; weight: chip.now ? Font.DemiBold : Font.Medium } }
                }
            }
        }
        Rectangle {
            anchors { right: parent.right; rightMargin: 26; verticalCenter: chips.verticalCenter; verticalCenterOffset: -9 }
            width: 40
            height: 40
            radius: 20
            color: Qt.rgba(1, 1, 1, plus.hovered ? 0.34 : 0.2)
            Glyph { anchors.centerIn: parent; name: "plus"; size: 20; color: "#ffffff" }
            HoverHandler { id: plus }
            TapHandler { onTapped: mission.desktopWanted() }
            Accessible.role: Accessible.Button
            Accessible.name: "New desktop"
        }
    }
    property int target: -1               // the desktop a carried window would go to
    function desktopAt(x, y) {
        if (y > strip.height) return -1
        for (let i = 0; i < mission.desktops.length; ++i) {
            const c = all.itemAt(i), p = c.mapFromItem(mission, x, y)
            if (p.x >= -11 && p.x <= c.width + 11) return mission.desktops[i].id
        }
        return -1
    }

    // ---- the windows ------------------------------------------------------------------------
    Repeater {
        model: mission.mine.slice().reverse() // the last used one lies on top
        Item {
            id: win
            required property var modelData
            required property int index
            readonly property var place: mission.places[modelData.address] || ({ x: modelData.x, y: modelData.y, w: modelData.w, h: modelData.h })
            readonly property real t: mission.held >= 0 ? mission.held : move.value
            readonly property bool lit: mission.over === modelData.address && !carry.active
            property bool counted: false

            Body { id: move; size: Math.sqrt(win.modelData.w * win.modelData.h) * 0.4; fine: 0.0006; Component.onCompleted: jump(mission.shown ? 1 : 0); onMovingChanged: win.count() }
            Body { id: toX; size: move.size; goal: win.place.x }
            Body { id: toY; size: move.size; goal: win.place.y }
            Body { id: toW; size: move.size; goal: win.place.w }
            function count() { if (move.moving !== counted) { counted = move.moving; mission.moving += counted ? 1 : -1 } }
            Component.onDestruction: if (counted) mission.moving -= 1
            Connections {
                target: mission
                function onGo(goal, speed) { if (mission.held >= 0) move.jump(mission.held); move.goal = goal; move.kick(speed) }
            }

            // Let go anywhere, it flies back on a spring with the speed of the hand; carried, it hangs from the pointer.
            Body { id: backX; size: 220; material: Newton.GEL }
            Body { id: backY; size: 220; material: Newton.GEL }
            Body { id: hang; size: 260; material: Newton.RUBBER; fine: 0.02; goal: carry.active ? Math.max(-14, Math.min(14, carry.centroid.velocity.x * 0.008)) : 0 }
            Body { id: lessen; size: 200; fine: 0.002; goal: carry.active ? Math.min(1, 190 / width) : 1; readonly property real width: win.place.w }
            readonly property real dx: carry.active ? carry.activeTranslation.x : backX.value
            readonly property real dy: carry.active ? carry.activeTranslation.y : backY.value

            visible: mission.there
            z: carry.active || backX.moving ? 1000 : index
            x: modelData.x + (toX.value - modelData.x) * t + dx
            y: modelData.y + (toY.value - modelData.y) * t + dy
            width: modelData.w + (toW.value - modelData.w) * t
            height: width * modelData.h / modelData.w
            scale: lessen.value * (1 + 0.012 * light.value)
            rotation: hang.value
            transformOrigin: Item.Center
            Body { id: light; size: 100; fine: 0.01; goal: win.lit ? 1 : 0 }

            WindowPicture {
                anchors.fill: parent
                look: mission.look
                picture: mission.picture
                handle: win.modelData.handle
                wide: win.modelData.w
                high: win.modelData.h
                edge: win.modelData.edge
                title: win.modelData.title
                active: win.modelData.active
                full: win.modelData.full
                chosen: win.lit && mission.mode !== "desktop"
            }
            Column {
                anchors { horizontalCenter: parent.horizontalCenter; bottom: parent.bottom; bottomMargin: -26 }
                visible: mission.mode !== "desktop"
                opacity: carry.active ? 0 : Math.max(0, win.t * 2 - 1)
                spacing: 2
                AppIcon { anchors.horizontalCenter: parent.horizontalCenter; width: 46; height: 46; source: win.modelData.source; plate: win.modelData.plate; dark: mission.look.dark; sharp: 92 }
                Text {
                    anchors.horizontalCenter: parent.horizontalCenter
                    width: Math.min(implicitWidth, Math.max(120, win.width))
                    elide: Text.ElideMiddle
                    opacity: win.lit ? 1 : 0
                    text: win.modelData.title
                    color: "#ffffff"
                    style: Text.Raised
                    styleColor: Qt.rgba(0, 0, 0, 0.45)
                    font { family: mission.look.font; pixelSize: 13; weight: Font.Medium }
                }
            }
            HoverHandler { onHoveredChanged: if (hovered) mission.over = win.modelData.address; else if (mission.over === win.modelData.address) mission.over = "" }
            TapHandler { onTapped: { win.z = 999; mission.picked(win.modelData.address); mission.close() } }
            DragHandler {
                id: carry
                target: null
                enabled: mission.mode === "all" && mission.shown
                onCentroidChanged: if (active) mission.target = mission.desktopAt(centroid.scenePosition.x, centroid.scenePosition.y)
                onActiveChanged: {
                    if (active) return
                    const to = mission.target
                    mission.target = -1
                    if (to > 0 && to !== mission.desktop) return mission.carriedTo(win.modelData.address, to)
                    backX.jump(activeTranslation.x)
                    backY.jump(activeTranslation.y)
                    backX.goal = backY.goal = 0
                    backX.kick(centroid.velocity.x)
                    backY.kick(centroid.velocity.y)
                }
            }
        }
    }
    Text {
        anchors.centerIn: parent
        visible: mission.there && mission.mine.length === 0 && mission.mode !== "desktop"
        opacity: mission.amount
        text: "No open windows"
        color: "#ffffff"
        font { family: mission.look.font; pixelSize: 20; weight: Font.DemiBold }
    }
}
