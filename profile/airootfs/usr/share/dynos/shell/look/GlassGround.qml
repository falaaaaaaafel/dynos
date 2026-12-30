import QtQuick
import QtQuick.Effects

// What lies behind the glass inside a window: a picture of a part of `of`, sharp and blurred. All panes above it share
// it, so a toolbar with ten buttons costs one blur, and one without glass none. The panes must not be inside `of`.
Item {
    id: ground
    required property Item of
    property rect area: Qt.rect(0, 0, of.width, of.height) // in the coordinates of `of`
    property alias sharp: sharp
    property alias soft: soft
    property bool live: true
    property int panes: 0                 // that are to be seen; LiquidGlass counts itself
    readonly property bool needed: live && panes > 0

    ShaderEffectSource { id: sharp; width: ground.area.width; height: ground.area.height; visible: false; sourceItem: ground.of; sourceRect: ground.area; live: ground.needed }
    MultiEffect { id: blurred; width: sharp.width; height: sharp.height; source: sharp; visible: false; autoPaddingEnabled: false; blurEnabled: true; blurMax: 48; blur: 1 }
    ShaderEffectSource { id: soft; width: sharp.width; height: sharp.height; visible: false; sourceItem: blurred; live: ground.needed }
}
