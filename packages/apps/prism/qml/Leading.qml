import QtQuick
import "../../shell/kit"
import "../../shell/look"

// Left of the title: the sidebar, Back and Forward.
Row {
    id: leading
    required property var look
    required property var space
    spacing: 8
    GlassButton { visible: leading.space.width > 380; look: leading.look; glyph: "panel-left"; hint: "Sidebar"; onClicked: leading.space.run("sidebar") }
    Item {
        visible: leading.space.width > 720
        width: visible ? 68 : 0
        height: 32
        Pane { anchors.fill: parent; look: leading.look; radius: height / 2; shadow: 0; contrast: 4.5 }
        GlassButton { width: 34; look: leading.look; flat: true; glyph: "chevron-left"; hint: "Back"; enabled: leading.space.now.back; onClicked: leading.space.run("back") }
        GlassButton { x: 34; width: 34; look: leading.look; flat: true; glyph: "chevron-right"; hint: "Forward"; enabled: leading.space.now.ahead; onClicked: leading.space.run("ahead") }
    }
}
