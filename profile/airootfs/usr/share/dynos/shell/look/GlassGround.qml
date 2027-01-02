import QtQuick
import QtQuick.Effects

// What lies behind the glass inside a window: a picture of a part of `of`, as soft as Constants > Appearance > Blur says. All panes above it share
// it, so a toolbar with ten buttons costs one blur, and one without glass none. The panes must not be inside `of`.
Item {
    id: ground
    required property Item of
    property rect area: Qt.rect(0, 0, of.width, of.height) // in the coordinates of `of`
    readonly property var soft: blur > 0 ? softened : sharp
    // What Constants > Appearance says (Desk.cpp), as in the compositor (Panes.cpp): a blur of 1 is a Gaussian of 8 pixels.
    readonly property var told: typeof desk === "undefined" ? null : desk
    readonly property real blur: told && told.blur !== undefined ? told.blur : 0.25
    readonly property real bend: told && told.bend !== undefined ? told.bend : 1
    readonly property real bare: told && told.bare !== undefined ? told.bare : 0 // how much less colour of its own than text needs (Tint.js)
    property bool live: true
    property int panes: 0                 // that are to be seen; LiquidGlass counts itself
    readonly property bool needed: live && panes > 0

    ShaderEffectSource { id: sharp; width: ground.area.width; height: ground.area.height; visible: false; sourceItem: ground.of; sourceRect: ground.area; live: ground.needed }
    MultiEffect { id: blurred; width: sharp.width; height: sharp.height; source: sharp; visible: false; autoPaddingEnabled: false; blurEnabled: ground.blur > 0; blurMax: 24; blur: ground.blur }
    ShaderEffectSource { id: softened; width: sharp.width; height: sharp.height; visible: false; sourceItem: blurred; live: ground.needed && ground.blur > 0 }
}
