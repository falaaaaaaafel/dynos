import QtQuick
import "../dynoshell/components/theme" as DynoShell

// An app's icon in the shape all icons of dynOS have. Icons made for dynOS fill it; any other is put on a
// plate of that shape, so the Dock stays even.
Item {
    id: icon

    property url source: ""
    property bool plate: true
    property bool dark: false
    property int sharp: 128               // pixels to load the picture with

    // As in Apple's grid the shape leaves a little room around it for its shadow.
    readonly property real body: width * 0.82

    DynoShell.SmoothRectangle {
        visible: icon.plate
        anchors.centerIn: parent
        width: icon.body
        height: icon.body
        radius: icon.body * 0.235
        smoothness: 0.6
        color: icon.dark ? "#3a3a3d" : "#ffffff"
        endColor: icon.dark ? "#232325" : "#e9e9ec"
        glass: 0.35
        shade: ({ enabled: true, blur: icon.width * 0.09, spread: 0, offsetX: 0, offsetY: icon.width * 0.03, glassColor: Qt.rgba(0, 0, 0, 0.28) })
    }

    Image {
        anchors.centerIn: parent
        width: icon.plate ? icon.body * 0.74 : icon.width
        height: width
        source: icon.source
        sourceSize: Qt.size(icon.sharp, icon.sharp)
        fillMode: Image.PreserveAspectFit
        mipmap: true
        asynchronous: true
        retainWhileLoading: true          // another size of it comes in its place, never nothing
    }
}
