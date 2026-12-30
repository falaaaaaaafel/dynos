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
        width: 68
        height: 32
        Pane { anchors.fill: parent; look: leading.look; radius: height / 2; shadow: 0; contrast: 4.5 }
        GlassButton { width: 34; look: leading.look; flat: true; glyph: "chevron-left"; hint: "Back"; enabled: leading.space.pane !== null && leading.space.pane.back.length > 0; onClicked: leading.space.run("back") }
        GlassButton { x: 34; width: 34; look: leading.look; flat: true; glyph: "chevron-right"; hint: "Forward"; enabled: leading.space.pane !== null && leading.space.pane.ahead.length > 0; onClicked: leading.space.run("ahead") }
    }
}
