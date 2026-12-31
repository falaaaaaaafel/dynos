import QtQuick
import "../../shell/kit"

// A window of Prism: the frame that all apps share, and what belongs into it.
AppWindow {
    id: window
    required property var prism
    property alias space: space
    signal newWindow(var urls)
    signal preferred(var prefs)
    width: 1080
    height: 720
    minimumWidth: 300
    minimumHeight: 340
    title: heading + " – Prism"
    heading: space.folio ? space.folio.title : "Prism"
    subtitle: !space.folio ? "" : space.folio.count > 1 ? (space.pdf ? "Page " + space.folio.labelOf(space.folio.current) + " of " + space.folio.count : (space.folio.current + 1) + " of " + space.folio.count) + (space.folio.dirty ? ", edited" : "") : space.folio.dirty ? "Edited" : ""
    frame.sideShown: space.sidebar && width > 620 && space.folio !== null
    leading: Leading { look: window.frame.barLook; space: space }
    tools: Tools { id: tools; look: window.frame.barLook; space: space }
    sidebar: Sidebar { anchors.fill: parent; look: window.look; space: space }

    Space {
        id: space
        anchors.fill: parent
        focus: true
        look: window.look
        prism: window.prism
        store: desk
        frame: window.frame
        bar: tools
        active: window.active
        full: window.visibility === Window.FullScreen
        onNewWindow: urls => window.newWindow(urls)
        onPreferred: prefs => window.preferred(prefs)
        onClosed: window.close()
        onMinimized: window.frame.minimize()
        onZoomed: window.frame.zoom(false)
        onFulled: window.visibility = window.visibility === Window.FullScreen ? Window.Windowed : Window.FullScreen
        onSidebarChanged: desk.remember("sidebar", String(sidebar))
    }
    Component.onCompleted: desk.offer(window, () => JSON.stringify(space.menus), id => space.ordered(id))
}
