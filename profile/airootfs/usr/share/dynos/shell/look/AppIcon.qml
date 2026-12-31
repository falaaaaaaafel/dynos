import QtQuick

// An app's icon in the shape all icons of dynOS have. Every picture brings that shape with it (shape-icon); one that does not is put
// on the plate that shape-icon would have given it, so the Dock stays even.
Item {
    id: icon

    property url source: ""
    property bool plate: true
    property bool dark: false             // where it lies; the plate is the same in both, as every other icon is
    property int sharp: 128               // pixels to load the picture with

    readonly property real body: width * 824 / 1024     // of the shape: the rest is the room around it, as in Apple's grid

    Image {
        visible: icon.plate
        anchors.fill: parent
        source: icon.plate ? "plate.svg" : ""
        sourceSize: Qt.size(icon.sharp, icon.sharp)
        mipmap: true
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
