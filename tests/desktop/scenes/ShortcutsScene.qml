import QtQuick
import "../shell/look"
import "../shell/panels"

// The list of all shortcuts, on the glass of a sheet.
Item {
    id: scene
    implicitWidth: 1280
    implicitHeight: 800
    Image { id: desk; anchors.fill: parent; source: "../wallpapers/newton-prism-dark.jpg"; fillMode: Image.PreserveAspectCrop; sourceSize.width: 1600 }
    GlassGround { id: backdrop; of: desk }
    Look { id: look; dark: true; ground: backdrop }
    Pane { anchors.fill: list; look: look; radius: 24 }
    ShortcutList { id: list; anchors.centerIn: parent; look: look }
    function at(t) {}
}
