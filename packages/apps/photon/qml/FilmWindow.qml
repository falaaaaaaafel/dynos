import QtQuick
import QtQuick.Window
import Dynos.Photon 1.0
import "../../shell/kit"
import "../../shell/look"

// A window that plays. It takes the shape of its film, and is dark while there is one.
AppWindow {
    id: window
    required property var player
    property alias theatre: theatre
    property bool sure: false             // what is not saved has been asked about
    signal newWindow(var paths)
    signal record(string kind)
    signal preferred(var prefs)
    width: 800
    height: 500
    minimumWidth: 340
    minimumHeight: 192
    glass: !theatre.dim && !look.solid && visibility !== Window.FullScreen // a film goes on below the bar
    look: Look { dark: desk.dark || theatre.dim; accent: desk.accent; solid: desk.solid }
    title: heading ? heading + " – Photon" : "Photon"
    heading: player.title + (theatre.cutter.unsaved ? " — Edited" : "")
    frame.sideShown: theatre.playlist && width > 520
    frame.sideWidth: 232
    sidebar: Playlist { anchors.fill: parent; look: window.look; theatre: theatre }
    tools: JobKey { look: window.frame.barLook; theatre: theatre }

    function room() { return Qt.size(Screen.width, Screen.height - 44) } // the bar of the desktop stays free
    function dots() { return Screen.devicePixelRatio }
    function resize(wide, high) { if (visibility === Window.Windowed || visibility === Window.AutomaticVisibility) photon.desktop.resize(window, Math.max(minimumWidth, wide), Math.max(minimumHeight, high)) }
    function pin(on) { photon.desktop.pin(window, on) }
    function setFull(on) { visibility = on ? Window.FullScreen : Window.Windowed }
    function minimize() { desk.minimize() }
    function zoom() { frame.zoom(false) }

    Theatre {
        id: theatre
        anchors.fill: parent
        focus: true
        look: window.look
        frame: window.frame
        player: window.player
        app: photon
        win: window
        full: window.visibility === Window.FullScreen
        fronts: window.active
        onPreferred: prefs => window.preferred(prefs)
        // The drawer makes the window wider, the film keeps its size.
        onPlaylistChanged: if (film && prefs.shapes && !full) window.resize(width + (playlist ? window.frame.sideWidth : 0), height)
    }
    Awake { window: window; on: theatre.film && window.player.playing }
    readonly property bool shaped: theatre.film && theatre.prefs.shapes && !theatre.editing && !theatre.playlist && !theatre.full
    onShapedChanged: photon.desktop.keepShape(window, shaped)

    onClosing: close => {
        if (sure || !theatre.cutter.unsaved) return
        close.accepted = false
        theatre.leave(() => { window.sure = true; window.close() })
    }
    Component.onCompleted: desk.offer(window, () => JSON.stringify(theatre.menus), id => theatre.run(id))
}
