import QtQuick
import "../../shell/kit"

// A window of Vault: the frame that all apps share, and what belongs into it.
AppWindow {
    id: window
    required property var vault
    property alias space: space
    signal newWindow(string location)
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
        onClosed: window.close()
        onMinimized: window.frame.minimize()
        onZoomed: window.frame.zoom(false)
        onSidebarChanged: desk.remember("sidebar", String(sidebar))
    }
    Loader { active: window.vault.menuBar; source: "DesktopMenu.qml"; onLoaded: { item.space = space; item.window = window } }
}
