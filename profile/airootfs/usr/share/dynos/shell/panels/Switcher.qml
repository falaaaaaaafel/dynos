import QtQuick
import Quickshell
import Quickshell.Wayland
import "../mission"

// ⌘Tab. The compositor says when it is pressed (hyprland.lua) and when ⌘ is let go of, which chooses. This takes the keyboard
// for the other keys; a quick ⌘Tab is over before it has it.
PanelWindow {
    id: panel
    required property var desk
    property bool open: false

    function step(way) {
        if (!open) {
            view.apps = desk.apps.running.map(id => ({ id: id, name: desk.apps.nameOf(id), source: desk.apps.iconOf(id), plate: !desk.apps.ours(id) }))
            if (!view.apps.length) return
            view.current = 0
            open = true
        }
        view.step(way)
    }
    function choose() { if (!open) return; open = false; desk.apps.open(view.apps[view.current].id) }

    screen: desk.screen
    visible: open || view.there
    mask: Region { width: panel.open ? panel.width : 0; height: panel.open ? panel.height : 0 }
    implicitWidth: view.implicitWidth + 80
    implicitHeight: view.implicitHeight + 80
    color: "transparent"
    exclusionMode: ExclusionMode.Ignore
    WlrLayershell.namespace: "dynos-switcher"
    WlrLayershell.layer: WlrLayer.Overlay
    WlrLayershell.keyboardFocus: open ? WlrKeyboardFocus.Exclusive : WlrKeyboardFocus.None
    BackgroundEffect.blurRegion: GlassArea { pane: view.pane }

    SwitcherView {
        id: view
        open: panel.open
        anchors.centerIn: parent
        width: implicitWidth
        height: implicitHeight
        most: panel.screen ? panel.screen.width - 160 : 1200
        look: panel.desk.look
        focus: true
        onChosen: index => { current = index; panel.choose() }
        Keys.onPressed: e => {
            const id = apps[current] ? apps[current].id : ""
            if (e.key === Qt.Key_Escape) panel.open = false
            else if (e.key === Qt.Key_Left) step(-1)
            else if (e.key === Qt.Key_Right) step(1)
            else if (e.key === Qt.Key_Return) panel.choose()
            else if (e.key === Qt.Key_H) panel.desk.apps.hide(id)
            else if (e.key === Qt.Key_Q) { panel.desk.apps.quit(id); apps = apps.filter(a => a.id !== id); current = Math.min(current, apps.length - 1); if (!apps.length) panel.open = false }
        }
        Keys.onReleased: e => { if ([Qt.Key_Meta, Qt.Key_Super_L, Qt.Key_Super_R, Qt.Key_Control].includes(e.key) && !e.isAutoRepeat) panel.choose() }
    }
}
