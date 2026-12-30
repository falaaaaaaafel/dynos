import QtQuick
import "../shell/kit"
import "../shell/look"

// The parts that apps share: a window with a sidebar, a toolbar, a list that is thrown past its end, and a menu.
Rectangle {
    id: scene
    implicitWidth: 1100
    implicitHeight: 640
    color: dark ? "#0b1020" : "#a9c8f2"
    property bool dark: false
    property int phase: 0
    Look { id: look; dark: scene.dark }

    AppFrame {
        id: frame
        x: 40; y: 30; width: 780; height: 560
        look: look
        title: "Documents"
        sheets: menu.there
        subtitle: "14 items, 212 GB available"
        leading: [GlassButton { look: frame.barLook; glyph: "chevron-left" }, GlassButton { look: frame.barLook; glyph: "chevron-right"; enabled: false }]
        tools: [GlassButton { look: frame.barLook; glyph: "layout-grid"; on: true }, GlassButton { look: frame.barLook; text: "Convert"; glyph: "replace" }, SearchField { look: frame.barLook; width: 150 }]
        sidebar: Column {
            width: parent.width
            SideRow { width: parent.width; look: look; heading: true; text: "Favourites" }
            SideRow { width: parent.width; look: look; glyph: "clock"; text: "Recents" }
            SideRow { width: parent.width; look: look; glyph: "file-text"; text: "Documents"; chosen: true }
            SideRow { width: parent.width; look: look; glyph: "download"; text: "Downloads"; count: "3" }
            SideRow { width: parent.width; look: look; heading: true; text: "Tags" }
            SideRow { width: parent.width; look: look; glyph: "circle"; tint: "#ff3b30"; text: "Urgent" }
        }
        ListView {
            id: list
            anchors.fill: parent
            topMargin: frame.barHeight
            model: 40
            delegate: Rectangle { required property int index; width: ListView.view.width; height: 28; color: index % 2 ? "transparent" : look.hover; Text { x: 14; anchors.verticalCenter: parent.verticalCenter; text: "File " + index; color: look.text; font { family: look.font; pixelSize: 13 } } }
            Scroller { id: scroller; anchors.fill: parent; view: list }
        }
    }
    MenuSheet {
        id: menu
        x: 560; y: 90; width: implicitWidth; height: implicitHeight
        look: frame.sheetLook
        items: [{ label: "Open", key: "⌘O", glyph: "folder-open" }, { label: "Quick Look", key: "Space", glyph: "eye" }, { line: true }, { label: "Convert to", glyph: "replace", items: [{ label: "PNG" }, { label: "JPEG" }, { label: "WebP" }, { label: "PDF" }] },
                { label: "Tags", glyph: "tag", checked: true }, { label: "Paste", key: "⌘V", glyph: "clipboard-paste", off: true }, { line: true }, { label: "Move to Trash", key: "⌘⌫", glyph: "trash-2", danger: true }]
    }
    function at(t) {
        if (t > 0.3 && phase < 1) { phase = 1; scroller.push(1500); menu.open = true }
        if (t > 1.1 && phase < 2) { phase = 2; scroller.push(-3000); menu.current = 3; menu.unfold() }
        if (t > 2.2 && phase < 3) { phase = 3; menu.current = 7 }
    }
}
