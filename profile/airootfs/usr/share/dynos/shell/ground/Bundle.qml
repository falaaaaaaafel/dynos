import QtQuick
import "../look/FileIcons.js" as FileIcons

// What hangs from the pointer while files are carried away from the desktop.
Item {
    id: bundle
    required property var ground
    property var files: []
    property point from                   // where it was taken, on the desktop
    signal begun()
    Drag.dragType: Drag.Automatic
    Drag.supportedActions: Qt.CopyAction | Qt.MoveAction | Qt.LinkAction
    Drag.mimeData: ({ "text/uri-list": files.map(f => f.url + "\r\n").join(""), "text/plain": files.map(f => f.path).join("\n") })
    Drag.imageSource: files.length ? FileIcons.pile(files, ground.look.dark, ground.look.accent) : ""
    Drag.imageSourceSize: Qt.size(64, 64)
    Drag.hotSpot: Qt.point(32, 32)
    Drag.onDragStarted: { begun(); ground.carriedFrom = from; ground.carrying = true }
    Drag.onDragFinished: ground.carrying = false
}
