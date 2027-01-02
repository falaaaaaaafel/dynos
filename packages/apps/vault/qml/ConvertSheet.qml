pragma ComponentBehavior: Bound
import QtQuick

// What the chosen files become. What a format does not know is not asked, and what is not installed says so.
Sheet {
    id: sheet
    required property var vault
    property var files: []
    property var all: []                  // see Convert::targets
    property string group: ""
    property string to: ""
    property int quality: 85
    property string size: "0"
    property bool metadata: true
    readonly property var target: all.find(t => t.id === to) || {}
    readonly property var groups: all.map(t => t.group).filter((g, i, list) => list.indexOf(g) === i)
    readonly property bool film: group === "Video"
    // Of a limit of size: how many are above it. The others stay as they are.
    readonly property int above: target.most ? files.filter(f => f.size > target.most).length : 0
    readonly property string told: !target.most || above === files.length ? "" : above === 0 ? (files.length === 1 ? "It is " + files[0].sizeText + " and needs no smaller copy." : "All of them are below this already.") : (files.length - above) + " of " + files.length + " are below this already and stay as they are."
    signal started(var files, var how)

    function ask(entries) {
        files = entries
        all = vault.targets(entries.map(e => e.mime))
        const first = all.find(t => !t.missing) || all[0]
        group = first.group
        to = first.id
        size = "0"
        open = true
    }
    title: files.length === 1 ? "Convert “" + files[0].name + "”" : "Convert " + files.length + " Items"
    buttons: [{ id: "", label: "Cancel" }, { id: "go", label: "Convert", accent: true, off: !target.id || target.missing !== "" || (target.most > 0 && above === 0) }]
    onCancelled: open = false
    onPressed: id => { open = false; if (id) started(files.map(f => f.path), { to: to, quality: quality, size: target.size ? Number(size) : 0, metadata: metadata }) }

    Column {
        width: parent.width
        spacing: 12
        Segments { visible: sheet.groups.length > 1; width: parent.width; look: sheet.look; items: sheet.groups.map(g => ({ id: g, label: g })); chosen: sheet.group; onPicked: g => { sheet.group = g; const f = sheet.all.filter(t => t.group === g); sheet.to = (f.find(t => !t.missing) || f[0]).id } }
        Grid {
            id: grid
            width: parent.width
            columns: Math.max(2, Math.floor(width / 110))
            spacing: 6
            Repeater {
                model: sheet.all.filter(t => t.group === sheet.group)
                Rectangle {
                    id: one
                    required property var modelData
                    readonly property bool on: sheet.to === modelData.id
                    width: (grid.width - (grid.columns - 1) * grid.spacing) / grid.columns
                    height: 32
                    radius: height / 2
                    opacity: modelData.missing ? 0.45 : 1
                    color: on ? sheet.look.accent : sheet.look.hover
                    border { width: activeFocus ? 2 : 0; color: on ? "#ffffff" : sheet.look.accent }
                    activeFocusOnTab: true
                    Accessible.role: Accessible.RadioButton
                    Accessible.name: modelData.label
                    Keys.onSpacePressed: sheet.to = modelData.id
                    Text { anchors.centerIn: parent; width: Math.min(implicitWidth, parent.width - 16); elide: Text.ElideRight; text: one.modelData.label; color: one.on ? "#ffffff" : sheet.look.text; font { family: sheet.look.font; pixelSize: 13; weight: Font.Medium } }
                    TapHandler { onTapped: sheet.to = one.modelData.id }
                }
            }
        }
        Text { width: parent.width; visible: text !== ""; textFormat: Text.PlainText; text: [sheet.target.missing ? "" : sheet.target.note || "", sheet.told].filter(t => t).join(" "); wrapMode: Text.Wrap; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 12 } }
        Text { width: parent.width; visible: !!sheet.target.missing; textFormat: Text.PlainText; text: sheet.target.missing || ""; wrapMode: Text.Wrap; color: sheet.look.red; font { family: sheet.look.font; pixelSize: 12 } }
        Item {
            width: parent.width
            height: 22
            visible: sheet.target.quality === true
            Text { id: word; width: 80; anchors.verticalCenter: parent.verticalCenter; text: "Quality"; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13 } }
            Slide { anchors { left: word.right; right: number.left; rightMargin: 10; verticalCenter: parent.verticalCenter } look: sheet.look; name: "Quality"; from: 10; to: 100; step: 5; value: sheet.quality; onMoved: v => sheet.quality = Math.round(v) }
            Text { id: number; width: 30; anchors { right: parent.right; verticalCenter: parent.verticalCenter } horizontalAlignment: Text.AlignRight; text: sheet.quality; color: sheet.look.quiet; font { family: sheet.look.font; pixelSize: 13; features: ({ tnum: 1 }) } }
        }
        Item {
            width: parent.width
            height: 28
            visible: sheet.target.size === true
            Text { id: large; width: 80; anchors.verticalCenter: parent.verticalCenter; text: "Size"; color: sheet.look.text; font { family: sheet.look.font; pixelSize: 13 } }
            Segments {
                anchors { left: large.right; right: parent.right }
                look: sheet.look
                items: sheet.film ? [{ id: "0", label: "Original" }, { id: "2160", label: "4K" }, { id: "1080", label: "1080p" }, { id: "720", label: "720p" }] : [{ id: "0", label: "Original" }, { id: "3840", label: "3840 px" }, { id: "1920", label: "1920 px" }, { id: "1024", label: "1024 px" }]
                chosen: sheet.size
                onPicked: id => sheet.size = id
            }
        }
        Check { visible: sheet.target.metadata === true; look: sheet.look; text: "Keep details such as camera, place and artist"; width: parent.width; on: sheet.metadata; onToggled: on => sheet.metadata = on }
    }
}
