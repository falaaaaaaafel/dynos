import QtQuick

// A name that lies on the wallpaper, whatever that looks like: it brings its own ground.
Rectangle {
    id: caption
    required property var look
    property alias text: words.text
    property alias words: words
    property real most: Infinity          // how wide the text may be
    implicitWidth: words.width + 2 * Math.round(words.font.pixelSize * 0.7)
    implicitHeight: Math.round(words.font.pixelSize * 1.7)
    radius: height / 2
    color: look.dark ? Qt.rgba(0.1, 0.1, 0.11, 0.66) : Qt.rgba(1, 1, 1, 0.78)
    Text {
        id: words
        anchors.centerIn: parent
        width: Math.min(implicitWidth, caption.most)
        elide: Text.ElideMiddle
        textFormat: Text.PlainText
        color: caption.look.text
        font { family: caption.look.font; pixelSize: 13; weight: Font.Medium }
    }
}
