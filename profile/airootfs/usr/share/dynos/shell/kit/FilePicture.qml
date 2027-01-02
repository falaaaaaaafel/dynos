import QtQuick
import "../look"
import "../look/FileIcons.js" as FileIcons

// One file as a picture: what is in it, or the sheet of its kind. `file`: of dock/Stack.js fileOf. What is in it takes a moment to
// be read, and is then there in its place.
Item {
    id: picture
    required property var look
    property var file: null
    property real size: 48
    readonly property bool app: !!file && file.app === true
    readonly property bool shows: small.status === Image.Ready
    width: size
    height: size
    AppIcon {                             // an app is its own icon
        anchors.fill: parent
        visible: picture.app
        source: picture.app ? picture.file.picture : ""
        plate: picture.app && picture.file.plate
        dark: picture.look.dark
        sharp: 128
    }
    Image {
        anchors.fill: parent
        visible: !picture.shows && !picture.app
        retainWhileLoading: true          // from light to dark without a gap
        sourceSize: Qt.size(picture.size * 2, picture.size * 2)
        source: picture.file && !picture.app ? FileIcons.of(picture.file, picture.size, "", picture.look.dark, picture.look.accent) : ""
    }
    Image {
        id: small
        antialiasing: true                // in the fan it is turned
        anchors { fill: parent; margins: picture.size * 0.05 }
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        source: picture.file && !picture.app && picture.size >= 28 ? picture.file.picture : ""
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
