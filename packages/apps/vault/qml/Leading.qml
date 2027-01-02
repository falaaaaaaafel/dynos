import QtQuick
import "../../shell/kit"

// Left of the title: Back and Forward. The sidebar comes and goes with the View menu.
GlassGroup {
    id: leading
    required property var space
    parted: true
    GlassButton { look: leading.look; flat: true; glyph: "chevron-left"; hint: "Back"; enabled: leading.space.pane !== null && leading.space.pane.back.length > 0; onClicked: leading.space.run("back") }
    GlassButton { look: leading.look; flat: true; glyph: "chevron-right"; hint: "Forward"; enabled: leading.space.pane !== null && leading.space.pane.ahead.length > 0; onClicked: leading.space.run("ahead") }
}
