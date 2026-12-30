pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/kit"
import "themes.js" as Themes

Sheet {
    id: sheet
    readonly property var set: room.settings
    readonly property var store: room.app.settings
    wide: 420
    tall: rows.implicitHeight + 2 * edge
    away: (room.height - Math.min(tall, room.height - 24)) / 2

    function show() { open = true; keys.forceActiveFocus() }
    onCancelled: shut()
    Item { id: keys; Keys.onEscapePressed: sheet.shut(); Keys.onReturnPressed: sheet.shut() }

    component Line: Item {
        property string label: ""
        default property alias control: end.data
        width: parent.width
        height: 34
        Text { anchors.verticalCenter: parent.verticalCenter; text: parent.label; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13 } }
        Row { id: end; anchors { right: parent.right; verticalCenter: parent.verticalCenter } spacing: 2 }
    }
    component Toggle: Line { id: toggle; property string name: ""; Switch { look: sheet.look; on: sheet.set[toggle.name]; onClicked: sheet.store.set(toggle.name, !sheet.set[toggle.name]) } }
    component Choice: Line {              // [[value, label]…]
        id: choice
        property string name: ""
        property var of: []
        Repeater { model: choice.of; GlassButton { required property var modelData; flat: true; look: sheet.look; text: modelData[1]; on: sheet.set[choice.name] === modelData[0]; onClicked: sheet.store.set(choice.name, modelData[0]) } }
    }
    component Stepper: Line {
        id: stepper
        property string text: ""
        signal step(int by)
        GlassButton { flat: true; look: sheet.look; glyph: "minus"; hint: "Less"; onClicked: stepper.step(-1) }
        Text { width: 40; anchors.verticalCenter: parent.verticalCenter; horizontalAlignment: Text.AlignHCenter; text: stepper.text; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13 } }
        GlassButton { flat: true; look: sheet.look; glyph: "plus"; hint: "More"; onClicked: stepper.step(1) }
    }
    component Menu: Line {
        id: list
        property string value: ""
        property var items: []
        GlassButton { id: opener; look: sheet.inner; text: list.value; onClicked: sheet.room.menu.put(opener.mapToItem(sheet.room, opener.width, opener.height + 4), list.items, true) }
    }

    Scroller { anchors.fill: page; view: page }
    Flickable {
        id: page
        anchors.fill: parent
        contentHeight: rows.implicitHeight
        clip: contentHeight > height + 1
        Column {
            id: rows
            width: parent.width
            Menu { label: "Font"; value: sheet.set.family || host.font; items: sheet.open ? host.fonts.map(f => ({ label: f, checked: f === (sheet.set.family || host.font), act: () => sheet.store.set("family", f) })) : [] }
            Stepper { label: "Size"; text: sheet.store.all.size; onStep: by => sheet.room.size(by) }
            Choice { label: "Lines"; name: "spacing"; of: [[1, "Close"], [1.15, "Normal"], [1.3, "Wide"]] }
            Menu { label: "Colours"; value: sheet.set.theme; items: Themes.names().map(n => ({ label: n, checked: n === sheet.set.theme, act: () => sheet.store.set("theme", n) })) }
            Stepper { label: "Opacity"; text: Math.round(100 - sheet.set.clear * 100) + " %"; onStep: by => sheet.store.set("clear", Math.max(0, Math.min(0.6, Math.round(sheet.set.clear * 20 - by) / 20))) }
            Choice { label: "Cursor"; name: "shape"; of: [[1, "Block"], [2, "Line"], [3, "Bar"]] }
            Toggle { label: "Cursor blinks"; name: "blink" }
            Toggle { label: "Ask before pasting several lines"; name: "guard" }
            Toggle { label: "Reopen windows at the start"; name: "restore" }
            Toggle { label: "Show the system in a new window"; name: "greets" }
            Toggle { label: "Status bar"; name: "strip" }
            Toggle { label: "Show load as heat"; name: "warmth" }
            Menu {
                label: "Profiles"
                value: Object.keys(sheet.store.profiles).length || "None"
                items: Object.keys(sheet.store.profiles).map(n => ({ label: n, items: [{ label: "Delete", danger: true, act: () => sheet.store.saveProfile(n, null) }] }))
                    .concat([{ line: true }, { label: "Save as Profile…", act: () => { sheet.shut(); sheet.room.keepProfile() } }].slice(Object.keys(sheet.store.profiles).length ? 0 : 1))
            }
        }
    }
}
