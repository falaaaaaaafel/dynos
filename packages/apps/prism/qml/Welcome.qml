pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// A window without a document: what was open before, and how to get something else.
Item {
    id: welcome
    required property var look
    required property var space
    readonly property var recents: space.prism.recents
    Column {
        visible: welcome.recents.length === 0
        anchors.centerIn: parent
        spacing: 12
        width: Math.min(360, parent.width - 2 * Corner.PAD)
        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: "Open an image or PDF"; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 17; weight: Font.DemiBold } }
        Text { width: parent.width; horizontalAlignment: Text.AlignHCenter; wrapMode: Text.Wrap; text: "Or drag files and folders into this window."; color: welcome.look.quiet; font { family: welcome.look.font; pixelSize: 13 } }
        GlassButton { anchors.horizontalCenter: parent.horizontalCenter; look: welcome.space.plain; text: "Open…"; accent: true; onClicked: welcome.space.run("open") }
    }
    GridView {
        id: grid
        visible: welcome.recents.length > 0
        readonly property int across: Math.max(1, Math.floor((width - 2 * leftMargin) / 168))
        anchors.fill: parent
        topMargin: welcome.space.above + Corner.PAD + 30
        bottomMargin: Corner.PLATE - 4
        leftMargin: Corner.PLATE - 4
        rightMargin: Corner.PLATE - 4
        cellWidth: Math.floor((width - 2 * leftMargin) / across)
        cellHeight: 176
        model: welcome.recents
        activeFocusOnTab: true
        delegate: Item {
            id: one
            required property var modelData
            required property int index
            width: grid.cellWidth
            height: grid.cellHeight
            Accessible.role: Accessible.ListItem
            Accessible.name: modelData.name
            Rectangle { anchors { fill: parent; margins: 4 } radius: 10; color: over.hovered || grid.activeFocus && grid.currentIndex === one.index ? welcome.look.hover : "transparent" }
            Image {
                id: picture
                anchors { horizontalCenter: parent.horizontalCenter; top: parent.top; topMargin: 12 }
                width: 130
                height: 112
                fillMode: Image.PreserveAspectFit
                asynchronous: true
                sourceSize: Qt.size(260, 224)
                source: "image://prism/" + encodeURIComponent(one.modelData.path)
                Rectangle { visible: picture.status === Image.Ready; anchors.centerIn: parent; width: parent.paintedWidth; height: parent.paintedHeight; color: "transparent"; border { width: 1; color: welcome.look.dark ? Qt.rgba(1, 1, 1, 0.14) : Qt.rgba(0, 0, 0, 0.13) } }
                Glyph { visible: picture.status === Image.Error; anchors.centerIn: parent; name: "file-x"; size: 40; line: 1.2; color: welcome.look.quiet }
            }
            Text { anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12 } horizontalAlignment: Text.AlignHCenter; wrapMode: Text.WrapAtWordBoundaryOrAnywhere; maximumLineCount: 2; elide: Text.ElideRight; textFormat: Text.PlainText; text: one.modelData.name; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 12 } }
            HoverHandler { id: over }
            TapHandler { onTapped: welcome.space.open([one.modelData.path]) }
        }
        Keys.onReturnPressed: if (currentIndex >= 0) welcome.space.open([welcome.recents[currentIndex].path])
    }
    Scroller { anchors.fill: grid; view: grid; visible: grid.visible }
    Text { visible: grid.visible; parent: grid.contentItem; x: Corner.PAD - grid.leftMargin; y: -30; text: "Recents"; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 15; weight: Font.DemiBold } }
}
