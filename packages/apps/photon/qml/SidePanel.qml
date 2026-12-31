pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner
import "../vault" as V

// What the film is, and how it looks and sounds: a pane of glass at the right.
Item {
    id: panel
    required property var look
    required property var theatre
    property string page: ""              // info, picture, sound, words; "": away
    property string last: "info"
    onPageChanged: if (page) { last = page; view.contentY = 0 }

    Pane { anchors.fill: parent; look: panel.look; radius: Corner.free(Math.min(width, height)); clear: 0.35 }
    V.Segments {
        id: tabs
        anchors { left: parent.left; right: parent.right; top: parent.top; margins: 12 }
        look: panel.look
        items: [{ id: "info", label: "Info" }].concat(panel.theatre.player.film ? [{ id: "picture", label: "Picture" }] : [], [{ id: "sound", label: "Sound" }], panel.theatre.player.film ? [{ id: "words", label: "Subtitles" }] : [])
        chosen: panel.last
        onPicked: id => panel.theatre.panel = id
    }
    Flickable {
        id: view
        anchors { left: parent.left; right: parent.right; top: tabs.bottom; bottom: parent.bottom; leftMargin: 14; rightMargin: 14; topMargin: 10; bottomMargin: 8 }
        contentHeight: pages.height
        clip: true
        Loader {
            id: pages
            width: view.width
            sourceComponent: panel.last === "picture" ? picture : panel.last === "sound" ? sound : panel.last === "words" ? words : info
        }
    }
    Scroller { anchors.fill: view; view: view }
    Component { id: info; InfoPage { look: panel.look; theatre: panel.theatre } }
    Component { id: picture; PicturePage { look: panel.look; theatre: panel.theatre } }
    Component { id: sound; SoundPage { look: panel.look; theatre: panel.theatre } }
    Component { id: words; WordsPage { look: panel.look; theatre: panel.theatre } }
}
