pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "../../shell/physics"
import "../../shell/physics/Newton.js" as Newton

// The tabs as bodies on a rail. The one that is taken along pushes the others out of its way; pulled off the rail it
// hangs from the pointer, and let go there it becomes a window. One tab alone is only a title.
Item {
    id: rail
    required property var room
    property real middle: width / 2       // of the window, for the title
    readonly property var tabs: room.tabs
    readonly property int count: tabs.length
    readonly property real gap: 2
    readonly property real rim: 3         // of the track around the tabs
    readonly property real wide: (width - 2 * rim - gap * (count - 1)) / Math.max(1, count) // they share all the room there is

    Text {
        visible: rail.count === 1
        readonly property real most: Math.min(rail.middle, rail.width - rail.middle) * 2
        width: Math.min(implicitWidth, Math.max(60, most))
        x: Math.max(0, Math.min(rail.width - width, rail.middle - width / 2))
        anchors.verticalCenter: parent.verticalCenter
        textFormat: Text.PlainText
        text: rail.room.heading
        elide: Text.ElideMiddle
        color: rail.room.look.text
        opacity: rail.room.active ? 1 : 0.5
        font { family: rail.room.look.font; pixelSize: 13; weight: Font.DemiBold }
    }

    // Too many for the place there is: only the one that is seen, and a menu with all.
    readonly property bool tight: count > 1 && wide < 84
    Rectangle {
        visible: rail.tight
        width: Math.min(200, rail.width)
        height: 30
        anchors.verticalCenter: parent.verticalCenter
        radius: height / 2
        color: rail.room.look.hover
        Text {
            anchors { left: parent.left; leftMargin: 12; right: which.left; rightMargin: 6; verticalCenter: parent.verticalCenter }
            textFormat: Text.PlainText
            text: rail.room.title
            elide: Text.ElideMiddle
            color: rail.room.look.text
            font { family: rail.room.look.font; pixelSize: 13; weight: Font.Medium }
        }
        Text { id: which; anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter } text: rail.room.current + 1 + "/" + rail.count; color: rail.room.look.quiet; font { family: rail.room.look.font; pixelSize: 12; features: { "tnum": 1 } } }
        TapHandler { onTapped: rail.room.menu.put(parent.mapToItem(rail.room, 0, parent.height + 4), rail.room.actions.filter(a => a.id === "show")) }
    }

    // The bodies stay the same while the tabs change places: a model that is told what moved.
    ListModel { id: order }
    onTabsChanged: {
        const keys = Array.from(tabs).map(t => t.serial)
        for (let i = order.count - 1; i >= 0; --i) if (!keys.includes(order.get(i).key)) order.remove(i)
        keys.forEach((key, i) => {
            let at = i
            while (at < order.count && order.get(at).key !== key) ++at
            at === order.count ? order.insert(i, { key: key }) : at !== i ? order.move(at, i, 1) : 0
        })
    }

    Rectangle {                           // one capsule holds them all
        visible: rail.count > 1 && !rail.tight
        anchors.verticalCenter: parent.verticalCenter
        width: parent.width
        height: 30 + 2 * rail.rim
        radius: height / 2
        color: rail.room.look.dark ? Qt.rgba(1, 1, 1, 0.07) : Qt.rgba(0, 0, 0, 0.06)
    }
    Repeater {
        model: order
        Item {
            id: body
            required property int key
            required property int index
            readonly property var modelData: Array.from(rail.tabs).find(t => t.serial === key) || null
            visible: rail.count > 1 && !rail.tight && modelData !== null
            readonly property bool current: rail.room.tab === modelData
            readonly property bool taken: drag.active
            readonly property bool torn: taken && Math.abs(drag.activeTranslation.y) > 34
            property var hang: ({ angle: 0, speed: 0 })
            property point last: Qt.point(0, 0)
            property point pace: Qt.point(0, 0)
            width: rail.wide
            height: 30
            y: (rail.height - height) / 2 + (torn ? drag.activeTranslation.y : 0)
            x: taken ? start + drag.activeTranslation.x : slide.value
            z: taken ? 2 : current ? 1 : 0
            property real start: 0

            Body { id: slide; size: body.width; material: Newton.GLASS; goal: body.taken ? body.x : rail.rim + body.index * (rail.wide + rail.gap) }
            property int was: index
            onIndexChanged: {             // pushed by the one that comes: equal bodies pass their speed on
                if (!taken && index !== was) slide.kick(Newton.collide(1, rail.push, 1, 0, Newton.world.restitution)[1] * desk.amount)
                was = index
            }
            transform: Rotation { origin.x: body.width / 2; origin.y: 0; angle: body.hang.angle * 180 / Math.PI }

            Rectangle {
                anchors.fill: parent
                radius: height / 2
                color: !body.current && !body.torn ? rail.room.look.hover : rail.room.look.dark ? Qt.rgba(1, 1, 1, 0.2) : "#ffffff"
                opacity: body.current || body.torn ? 1 : over.hovered ? 0.5 : 0
            }
            Text {
                // Room for the cross and the dot only while they are there, on both sides alike: the name stays in the middle.
                width: parent.width - 2 * (over.hovered || news.visible ? 24 : 12)
                anchors.centerIn: parent
                horizontalAlignment: Text.AlignHCenter
                textFormat: Text.PlainText
                text: body.modelData ? body.modelData.title : ""
                elide: Text.ElideMiddle
                color: body.current ? rail.room.look.text : rail.room.look.quiet
                font { family: rail.room.look.font; pixelSize: 13; weight: body.current ? Font.Medium : Font.Normal }
            }
            Rectangle {                   // something was said there since one last looked
                id: news
                anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                width: 6
                height: 6
                radius: 3
                visible: !body.current && kind > 0
                readonly property int kind: body.modelData ? body.modelData.news : 0
                color: kind > 1 ? rail.room.look.red : rail.room.look.quiet
            }
            Glyph {
                x: 9
                anchors.verticalCenter: parent.verticalCenter
                name: "x"
                size: 12
                line: 2.4
                color: rail.room.look.quiet
                visible: over.hovered && !body.taken
                TapHandler { margin: 6; onTapped: rail.room.tab === body.modelData ? rail.room.run("close") : body.modelData.closeAll() }
            }
            HoverHandler { id: over }
            TapHandler { acceptedButtons: Qt.LeftButton; onTapped: rail.room.current = body.index; onDoubleTapped: { rail.room.current = body.index; rail.room.run("rename") } }
            TapHandler { acceptedButtons: Qt.MiddleButton; onTapped: body.modelData.closeAll() }
            DragHandler {
                id: drag
                target: null
                onActiveChanged: {
                    if (active) { body.start = slide.value; body.last = Qt.point(0, 0); body.pace = Qt.point(0, 0); return }
                    slide.value = body.start + activeTranslation.x
                    slide.speed = rail.push
                    slide.go()
                    if (Math.abs(activeTranslation.y) > 34) Qt.callLater(rail.room.tearOff, body.modelData)
                    body.hang = { angle: 0, speed: 0 }
                }
            }
            FrameAnimation {              // it hangs from the pointer: the pointer pulls, its weight swings
                running: body.taken
                onTriggered: {
                    const dt = Math.max(0.004, Math.min(frameTime, 0.05)), at = drag.activeTranslation
                    const pace = Qt.point((at.x - body.last.x) / dt, (at.y - body.last.y) / dt)
                    if (body.torn && desk.amount > 0)
                        body.hang = Newton.swing(body.hang, body.height * 2, (pace.x - body.pace.x) / dt * 0.05, 0, 0.18, dt)
                    else
                        body.hang = { angle: body.hang.angle * 0.8, speed: 0 }
                    body.last = Qt.point(at.x, at.y)
                    body.pace = pace
                    rail.push = pace.x
                    const to = Math.max(0, Math.min(rail.count - 1, Math.round((body.x - rail.rim) / (rail.wide + rail.gap))))
                    if (!body.torn && to !== body.index) rail.room.moveTab(body.index, to)
                }
            }
        }
    }
    property real push: 0                 // speed of the tab that is taken along, px/s
}
