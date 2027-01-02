import QtQuick
import "../../shell/kit"

// Left of the title: Back and Forward, once there is somewhere to go.
GlassGroup {
    id: leading
    required property var space
    parted: true
    visible: space.width > 560 && (space.now.back || space.now.ahead)
    GlassButton { look: leading.look; flat: true; glyph: "chevron-left"; hint: "Back"; enabled: leading.space.now.back; onClicked: leading.space.run("back") }
    GlassButton { look: leading.look; flat: true; glyph: "chevron-right"; hint: "Forward"; enabled: leading.space.now.ahead; onClicked: leading.space.run("ahead") }
}
