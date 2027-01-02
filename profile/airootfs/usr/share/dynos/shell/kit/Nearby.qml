import QtQuick
import QtQuick.Shapes

// The devices that LocalSend and Quick Share have found, each with how far the files are on their way. Until there is one: that it is looking.
Item {
    id: view
    required property var look
    property bool there: true
    property string things: ""            // what is sent
    property var people: []               // [{ id, name, kind }]
    property var steps: ({})              // id: { state: "waits" | "goes" | "done" | "no", part: 0 … 1, text }
    property string wrong: ""
    property bool alone: false            // nobody for a while: how the other side is found
    property bool without: false          // LocalSend is not here, only Quick Share
    signal chosen(string id)
    // Rows of four; the first one has its place from the start, so the window does not jump when somebody is found.
    readonly property int cell: 98
    readonly property int row: 118
    readonly property int rows: Math.max(1, Math.min(2, Math.ceil(people.length / 4)))
    implicitWidth: 4 * cell + 2 * 24
    implicitHeight: 82 + Math.max(rows * row, 78 + 17 + 4 + 3 * 17) // the hint for both kinds of phone has three lines above the button
    width: implicitWidth
    height: implicitHeight

    component Words: Text { textFormat: Text.PlainText; color: view.look.text; font { family: view.look.font; pixelSize: 13 } }
    Words { id: title; x: 24; y: 22; width: 4 * view.cell; text: "Share"; font { pixelSize: 16; weight: Font.DemiBold } }
    Words { id: what; anchors { left: title.left; top: title.bottom; topMargin: 4 } width: 4 * view.cell; text: view.things; elide: Text.ElideMiddle; color: view.look.quiet }

    // Nobody yet: waves on water, each a little fainter the further it is.
    Item {
        visible: !view.people.length
        anchors { horizontalCenter: parent.horizontalCenter; top: what.bottom; topMargin: 18 }
        width: 4 * view.cell
        height: view.row
        Repeater {
            model: view.wrong ? 0 : 3
            Rectangle {
                id: wave
                required property int index
                property real way: 0
                anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.top; verticalCenterOffset: 34 }
                width: 14 + 90 * way
                height: width
                radius: width / 2
                color: "transparent"
                border { width: 1.5; color: view.look.accent }
                // The energy of a ring on water spreads over its length: twice as far, half of it.
                opacity: Math.min(1, 14 / width * 2.2) * (1 - way)
                SequentialAnimation on way {
                    running: view.there && !view.people.length && !view.wrong
                    loops: Animation.Infinite
                    PauseAnimation { duration: wave.index * 700 }
                    NumberAnimation { from: 0; to: 1; duration: 2100 }
                    PauseAnimation { duration: (2 - wave.index) * 700 }
                }
            }
        }
        Rectangle { anchors { horizontalCenter: parent.horizontalCenter; verticalCenter: parent.top; verticalCenterOffset: 34 } width: 14; height: 14; radius: 7; color: view.look.accent; visible: !view.wrong }
        Column {
            y: view.wrong ? 46 - height / 2 : 78
            width: parent.width
            spacing: 4
            Words { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: view.wrong || "Looking for devices nearby…" }
            Words { visible: view.alone && !view.wrong; width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; color: view.look.quiet; text: view.without ? "Open Quick Share on the Android phone, with both on the same Wi-Fi." : "Open LocalSend on the other device, with both on the same Wi-Fi. It is free in the App Store and on Google Play. An Android phone also shows up when its Quick Share is open." }
        }
    }

    Flickable {
        id: page
        visible: view.people.length > 0
        anchors { left: title.left; right: title.right; top: what.bottom; topMargin: 18; bottom: parent.bottom }
        clip: true
        contentHeight: crowd.height
        Grid {
            id: crowd
            columns: 4
            Repeater {
                model: view.people
                Item {
                    id: person
                    required property var modelData
                    readonly property var step: view.steps[modelData.id] || { state: "", part: 0, text: "" }
                    width: view.cell
                    height: view.row
                    Rectangle {
                        id: face
                        anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 4 }
                        width: 60
                        height: 60
                        radius: 30
                        color: Qt.alpha(view.look.text, over.containsMouse ? 0.16 : 0.1)
                        Words { anchors.centerIn: parent; text: person.modelData.name.trim().split(/\s+/).slice(0, 2).map(w => w[0] || "").join("").toUpperCase(); font { pixelSize: 21; weight: Font.Medium } }
                    }
                    Shape {
                        anchors { fill: face; margins: -4 }
                        preferredRendererType: Shape.CurveRenderer
                        visible: person.step.state === "waits" || person.step.state === "goes" || person.step.state === "done"
                        ShapePath { strokeColor: Qt.alpha(view.look.accent, 0.25); strokeWidth: 3; fillColor: "transparent"; PathAngleArc { centerX: 34; centerY: 34; radiusX: 32; radiusY: 32; startAngle: 0; sweepAngle: 360 } }
                        ShapePath { strokeColor: view.look.accent; strokeWidth: 3; fillColor: "transparent"; capStyle: ShapePath.RoundCap; PathAngleArc { centerX: 34; centerY: 34; radiusX: 32; radiusY: 32; startAngle: -90; sweepAngle: 360 * person.step.part } }
                    }
                    Words { id: name; anchors { top: face.bottom; topMargin: 10 } width: parent.width; horizontalAlignment: Text.AlignHCenter; text: person.modelData.name; elide: Text.ElideRight; maximumLineCount: 1; font.pixelSize: 12 }
                    Words { anchors { top: name.bottom; topMargin: 2 } width: parent.width; horizontalAlignment: Text.AlignHCenter; text: person.step.text || person.modelData.kind || ""; color: view.look.quiet; elide: Text.ElideRight; font.pixelSize: 11 }
                    MouseArea { id: over; anchors.fill: parent; hoverEnabled: true; onClicked: view.chosen(person.modelData.id) }
                }
            }
        }
    }
    Scroller { anchors.fill: page; view: page; visible: page.visible }
    // Two lines beside the button of the window
    Words { visible: view.people.length > 0 && view.wrong !== ""; anchors { left: title.left; right: title.right; rightMargin: 90; top: parent.bottom; topMargin: 2 } text: view.wrong; wrapMode: Text.Wrap; maximumLineCount: 2; elide: Text.ElideRight; color: view.look.quiet; font.pixelSize: 12 }
}

