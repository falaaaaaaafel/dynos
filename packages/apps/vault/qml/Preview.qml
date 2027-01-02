pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// What is in a file, as far as it can be shown without its app.
Item {
    id: preview
    required property var look
    required property var details         // a Details, or something like it
    property string home: ""
    property real corner: Corner.free(Math.min(width, height))
    signal wanted()                      // play it, but we cannot
    readonly property string way: details.view || "none"
    readonly property bool still: way === "image" || way === "moving" || way === "video" || way === "sound"

    function url(path) { return "file://" + path.split("/").map(encodeURIComponent).join("/") }
    function page(n) { return details.picture.replace("/full/", "/page/") + "/" + n }

    FileIcon {                            // what has no picture shows its drawing
        anchors.centerIn: parent
        visible: preview.still ? large.status !== Image.Ready || large.implicitWidth < 2 : !loader.item
        size: Math.min(preview.width, preview.height, 260) * 0.8
        entry: preview.details.entry && preview.details.entry.path ? preview.details.entry : null
        look: preview.look
        home: preview.home
    }
    Image {
        id: large
        anchors.fill: parent
        visible: preview.still && preview.way !== "moving" && implicitWidth > 1
        asynchronous: true
        fillMode: Image.PreserveAspectFit
        sourceSize: Qt.size(Math.ceil(width * Screen.devicePixelRatio / 256) * 256, Math.ceil(height * Screen.devicePixelRatio / 256) * 256)
        source: preview.still ? preview.details.picture : ""
    }
    Loader {
        id: loader
        anchors.fill: parent
        sourceComponent: ({ moving: moving, text: text, pages: pages, archive: archive, video: media, sound: media })[preview.way] || null
    }

    Component { id: moving; AnimatedImage { fillMode: Image.PreserveAspectFit; source: preview.url(preview.details.path); asynchronous: true } }
    Component {
        id: text
        Rectangle {
            color: preview.look.dark ? "#161618" : "#ffffff"
            radius: preview.corner
            border { width: 1; color: preview.look.line }
            Flickable {
                id: page
                anchors { fill: parent; margins: 1 }
                clip: true
                contentHeight: words.height + 32
                Text {
                    id: words
                    x: 18
                    y: 16
                    width: page.width - 36
                    wrapMode: Text.WrapAtWordBoundaryOrAnywhere
                    textFormat: preview.details.coloured ? Text.StyledText : Text.PlainText
                    text: preview.details.text
                    color: preview.look.text
                    font { family: preview.details.coloured ? "monospace" : preview.look.font; pixelSize: preview.details.coloured ? 12 : 13 }
                    lineHeight: 1.25
                }
            }
            Scroller { anchors.fill: page; view: page }
        }
    }
    Component {
        id: pages
        Item {
            ListView {
                id: list
                anchors.fill: parent
                clip: true
                spacing: 12
                model: preview.details.pages
                delegate: Rectangle {
                    required property int index
                    width: Math.min(list.width - 24, 900)
                    x: (list.width - width) / 2
                    height: width / (preview.details.ratio || 0.707)
                    color: "#ffffff"
                    border { width: 1; color: preview.look.line }
                    Image { anchors { fill: parent; margins: 1 } asynchronous: true; fillMode: Image.PreserveAspectFit; sourceSize.width: Math.ceil(width * Screen.devicePixelRatio / 256) * 256; source: preview.page(parent.index + 1) }
                }
            }
            Scroller { anchors.fill: list; view: list }
        }
    }
    Component {
        id: archive
        Rectangle {
            color: preview.look.dark ? "#161618" : "#ffffff"
            radius: preview.corner
            border { width: 1; color: preview.look.line }
            ListView {
                id: list
                anchors { fill: parent; margins: 8 }
                clip: true
                model: preview.details.inside
                delegate: Item {
                    id: line
                    required property string modelData
                    readonly property bool folder: modelData.endsWith("/")
                    width: list.width
                    height: 22
                    Glyph { x: 6; anchors.verticalCenter: parent.verticalCenter; size: 14; name: line.folder ? "folder" : "file"; color: preview.look.quiet }
                    Text { anchors { left: parent.left; leftMargin: 28; right: parent.right; rightMargin: 6; verticalCenter: parent.verticalCenter } elide: Text.ElideMiddle; textFormat: Text.PlainText; text: line.modelData; color: preview.look.text; font { family: preview.look.font; pixelSize: 12 } }
                }
            }
            Scroller { anchors.fill: list; view: list }
        }
    }
    Component {                           // it plays only when asked: looking through a folder stays silent
        id: media
        Item {
            readonly property string path: preview.details.path
            onPathChanged: player.source = "" // the next file begins silent too
            Loader { id: player; anchors.fill: parent; onStatusChanged: if (status === Loader.Error) preview.wanted() }
            GlassButton { visible: player.status !== Loader.Ready; anchors.centerIn: parent; look: preview.look; width: 56; height: 56; glyph: "play"; hint: "Play"; onClicked: player.setSource("Player.qml", { look: preview.look, url: preview.url(preview.details.path) }) }
        }
    }
}
