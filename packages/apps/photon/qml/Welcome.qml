pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "../../shell/look"
import "../../shell/look/Corner.js" as Corner

// An empty window: what one saw last, what can be opened, what can be recorded, and what a power cut has left.
Item {
    id: welcome
    required property var look
    required property var theatre
    readonly property var recent: photon.recent
    readonly property var leftovers: photon.recorder.leftovers
    // Where a film shows itself: where one was, otherwise after a tenth, for the first second is often black; never behind its end.
    function moment(at, length) { const t = Math.max(1, at || length * 0.1); return length > 0 ? Math.min(t, Math.max(length - 1, length / 2)) : t }

    Flickable {
        id: view
        anchors.fill: parent
        topMargin: Corner.BAR
        contentHeight: column.height + Corner.PAD
        clip: true
        Column {
            id: column
            x: Math.max(Corner.PAD, (view.width - width) / 2)
            width: Math.min(960, view.width - 2 * Corner.PAD)
            topPadding: Corner.PAD
            spacing: 22

            Repeater {                    // recordings that were not finished
                model: welcome.leftovers
                Rectangle {
                    id: rest
                    required property var modelData
                    width: column.width
                    height: 56
                    radius: Corner.free(height)
                    color: welcome.look.hover
                    Glyph { x: 16; anchors.verticalCenter: parent.verticalCenter; name: "circle-alert"; size: 20; color: welcome.look.text }
                    Column {
                        anchors { left: parent.left; leftMargin: 48; right: keys.left; rightMargin: 8; verticalCenter: parent.verticalCenter }
                        Text { width: parent.width; elide: Text.ElideRight; text: "A recording of " + Qt.formatDateTime(rest.modelData.when, "d MMMM, hh:mm") + " was cut short"; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 13; weight: Font.Medium } }
                        Text { text: photon.size(rest.modelData.size) + " are still there"; color: welcome.look.quiet; font { family: welcome.look.font; pixelSize: 11 } }
                    }
                    Row {
                        id: keys
                        anchors { right: parent.right; rightMargin: 12; verticalCenter: parent.verticalCenter }
                        spacing: 8
                        GlassButton { look: welcome.look; flat: true; text: "Delete…"; onClicked: welcome.theatre.discard(rest.modelData) }
                        GlassButton { look: welcome.look; flat: true; on: true; text: "Save"; onClicked: photon.recorder.rescue(rest.modelData.folder) }
                    }
                }
            }

            Grid {                        // what one can do
                id: deeds
                width: parent.width
                columns: width > 560 ? 4 : 2
                spacing: 12
                Repeater {
                    model: [["open", "film", "Open a File", "⌘O"], ["record:film", "camera", "Record a Movie", "⇧⌘N"], ["record:sound", "mic", "Record a Sound", "⌃⌥⌘N"], ["record:screen", "monitor", "Record the Screen", "⌃⌘N"]]
                    Rectangle {
                        id: deed
                        required property var modelData
                        width: (deeds.width - (deeds.columns - 1) * deeds.spacing) / deeds.columns
                        height: 104
                        radius: Corner.free(height)
                        color: over.hovered || touch.pressed ? Qt.tint(welcome.look.hover, welcome.look.hover) : welcome.look.hover
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData[2]
                        Keys.onSpacePressed: welcome.theatre.run(modelData[0])
                        Keys.onReturnPressed: welcome.theatre.run(modelData[0])
                        border { width: activeFocus ? 2 : 0; color: welcome.look.accent }
                        Glyph { x: 14; y: 16; name: deed.modelData[1]; size: 24; line: 1.6; color: welcome.look.text }
                        Text { x: 14; y: 56; width: parent.width - 24; elide: Text.ElideRight; text: deed.modelData[2]; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 13; weight: Font.Medium } }
                        Text { x: 14; y: 75; text: deed.modelData[3]; color: welcome.look.quiet; font { family: welcome.look.font; pixelSize: 12 } }
                        HoverHandler { id: over }
                        TapHandler { id: touch; onTapped: welcome.theatre.run(deed.modelData[0]) }
                    }
                }
            }

            Text { visible: welcome.recent.length > 0; text: "Recents"; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 15; weight: Font.DemiBold } }
            Grid {
                id: films
                visible: welcome.recent.length > 0
                width: parent.width
                columns: Math.max(2, Math.floor((width + 12) / 172))
                columnSpacing: 12
                rowSpacing: 16
                Repeater {
                    model: welcome.recent.slice(0, 12)
                    Item {
                        id: film
                        required property var modelData
                        width: (films.width - (films.columns - 1) * films.columnSpacing) / films.columns
                        height: poster.height + 40
                        activeFocusOnTab: true
                        Accessible.role: Accessible.Button
                        Accessible.name: modelData.title
                        Keys.onReturnPressed: welcome.theatre.run("recent:" + modelData.path)
                        Rectangle {
                            id: poster
                            width: parent.width
                            height: Math.round(width * 9 / 16)
                            radius: Corner.free(height) / 2
                            color: welcome.look.dark ? "#2c2c2f" : "#e4e4e9"
                            Glyph { anchors.centerIn: parent; visible: picture.status !== Image.Ready; name: film.modelData.film ? "film" : "music"; size: 26; line: 1.5; color: welcome.look.quiet }
                            Image { id: picture; anchors.fill: parent; asynchronous: true; fillMode: Image.PreserveAspectCrop; source: film.modelData.film ? photon.still(film.modelData.path, welcome.moment(film.modelData.at || 0, film.modelData.length || 0), 200) : "" }
                            // How much of it one has seen. A length that is not known gives no share.
                            Rectangle { visible: film.modelData.at > 0 && film.modelData.length > 0; anchors { left: parent.left; bottom: parent.bottom; margins: 7 } width: parent.width - 14; height: 3; radius: 1.5; color: Qt.rgba(1, 1, 1, 0.45); Rectangle { width: parent.width * Math.min(1, film.modelData.at / Math.max(1, film.modelData.length)); height: 3; radius: 1.5; color: "#ffffff" } }
                            Corners { anchors.fill: parent; radius: parent.radius; page: welcome.theatre.frame.paper }
                            Rectangle { anchors.fill: parent; radius: parent.radius; color: "transparent"; border { width: film.activeFocus ? 2 : 1; color: film.activeFocus ? welcome.look.accent : welcome.look.line } }
                        }
                        Text { anchors { top: poster.bottom; topMargin: 6; left: parent.left; right: parent.right } textFormat: Text.PlainText; text: film.modelData.title; elide: Text.ElideMiddle; color: welcome.look.text; font { family: welcome.look.font; pixelSize: 12; weight: Font.Medium } }
                        Text { anchors { top: poster.bottom; topMargin: 22 } text: film.modelData.at > 0 ? photon.clock(film.modelData.length - film.modelData.at) + " left" : photon.clock(film.modelData.length); color: welcome.look.quiet; font { family: welcome.look.font; pixelSize: 11; features: ({ tnum: 1 }) } }
                        TapHandler { acceptedButtons: Qt.LeftButton | Qt.RightButton; onTapped: (point, button) => { if (button === Qt.LeftButton) welcome.theatre.run("recent:" + film.modelData.path); else { const p = film.mapToItem(null, point.position.x, point.position.y); welcome.theatre.popup([{ id: "recent:" + film.modelData.path, label: "Open" }, { line: true }, { id: "forget:" + film.modelData.path, label: "Remove from Recents" }, { id: "clear-recent", label: "Clear Recents" }], p.x, p.y, welcome.theatre.run) } } }
                    }
                }
            }
            Text { visible: welcome.recent.length === 0; width: parent.width; wrapMode: Text.Wrap; text: photon.isPrivate ? "Private: what you play is not remembered." : "Drop films, sounds, folders or playlists here."; color: welcome.look.quiet; font { family: welcome.look.font; pixelSize: 13 } }
        }
    }
    Scroller { anchors.fill: view; view: view }
}
