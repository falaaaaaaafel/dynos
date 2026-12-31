import QtQuick
import "../look/FileIcons.js" as FileIcons
import "../physics"

// One file as a picture: what is in it, or the sheet of its kind. `file`: of dock/Stack.js fileOf. What is in it takes a moment to
// be read, and then comes out of the sheet; what somebody else shows already is there at once.
Item {
    id: picture
    required property var look
    property var file: null
    property real size: 48
    readonly property bool shows: small.status === Image.Ready
    onShowsChanged: if (shows && begun) { come.jump(0); come.goal = 1 } else come.jump(1)
    property bool begun: false
    Component.onCompleted: begun = true
    Body { id: come; size: picture.size; fine: 0.004; goal: 1 }
    width: size
    height: size
    Image {
        anchors.fill: parent
        visible: opacity > 0
        opacity: picture.shows ? 1 - come.value : 1
        retainWhileLoading: true          // from light to dark without a gap
        sourceSize: Qt.size(picture.size * 2, picture.size * 2)
        source: picture.file ? FileIcons.of(picture.file, picture.size, "", picture.look.dark, picture.look.accent) : ""
    }
    Image {
        id: small
        antialiasing: true                // in the fan it is turned
        opacity: come.value
        anchors { fill: parent; margins: picture.size * 0.05 }
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        source: picture.file && picture.size >= 28 ? picture.file.picture : ""
        sourceSize: Qt.size(160, 160)
        Rectangle {
            anchors.centerIn: parent
            visible: picture.shows
            width: small.paintedWidth
            height: small.paintedHeight
            antialiasing: true
            color: "transparent"
            border { width: 1; color: picture.look.dark ? Qt.rgba(1, 1, 1, 0.22) : Qt.rgba(0, 0, 0, 0.18) }
        }
    }
}
