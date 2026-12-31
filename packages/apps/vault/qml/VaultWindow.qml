import QtQuick
import "../../shell/kit"

// A window of Vault: the frame that all apps share, and what belongs into it.
AppWindow {
    id: window
    required property var vault
    property alias space: space
    signal newWindow(string location)
    signal preferred(var prefs)
    width: 960
    height: 620
    minimumWidth: 268
    minimumHeight: 320
    title: heading + " – Vault"
    heading: space.pane && space.pane.list ? space.pane.list.title : ""
    frame.sideShown: space.sidebar && width > 560
    leading: Leading { look: window.frame.barLook; space: space }
    tools: Tools { id: tools; look: window.frame.barLook; space: space }
    sidebar: Sidebar { id: places; anchors.fill: parent; look: window.look; space: space }

    Space {
        id: space
        anchors.fill: parent
        focus: true
        look: window.look
        vault: window.vault
        store: desk
        frame: window.frame
        bar: tools
        sidebarItem: places
        onNewWindow: location => window.newWindow(location)
        onPreferred: prefs => window.preferred(prefs)
        onClosed: window.close()
        onMinimized: window.frame.minimize()
        onZoomed: window.frame.zoom(false)
        onSidebarChanged: desk.remember("sidebar", String(sidebar))
    }
    // The Touch Bar names what is chosen, and shows what can be done with it.
    readonly property string picked: {
        space.turn
        const l = space.pane ? space.pane.list : null, one = l && l.picks === 1 && l.current >= 0 ? l.get(l.current) : null
        return JSON.stringify({ count: l ? l.picks : 0, name: one && one.name || "" })
    }
    onPickedChanged: if (active) desk.picked(picked)
    onActiveChanged: if (active) desk.picked(picked)
    Component.onDestruction: desk.picked('{"count":0}')
    Component.onCompleted: desk.offer(window, () => JSON.stringify(space.menus), id => space.ordered(id))
}
