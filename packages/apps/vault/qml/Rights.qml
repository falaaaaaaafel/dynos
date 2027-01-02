pragma ComponentBehavior: Bound
import QtQuick

// Who may do what with a file.
Column {
    id: rights
    required property var look
    required property var details         // a Details
    property bool folder: false
    property bool fixed: false            // not ours to change
    signal allowed(int mode)
    readonly property var kinds: [["Read", 4], ["Write", 2], [folder ? "Enter" : "Run", 1]]
    readonly property real lead: 62
    spacing: 7
    Row {
        x: rights.lead
        Repeater { model: rights.kinds; Text { required property var modelData; width: (rights.width - rights.lead) / 3; text: modelData[0]; color: rights.look.quiet; font { family: rights.look.font; pixelSize: 11 } } }
    }
    Repeater {
        model: [["Owner", 6], ["Group", 3], ["Others", 0]]
        Row {
            id: who
            required property var modelData
            Text { width: rights.lead; anchors.verticalCenter: parent.verticalCenter; text: who.modelData[0]; color: rights.look.quiet; font { family: rights.look.font; pixelSize: 12 } }
            Repeater {
                model: rights.kinds
                Check { required property var modelData; readonly property int bit: modelData[1] << who.modelData[1]; width: (rights.width - rights.lead) / 3; look: rights.look; Accessible.name: who.modelData[0] + ": " + modelData[0]; on: (rights.details.mode & bit) !== 0; enabled: !rights.fixed; onToggled: on => rights.allowed(on ? rights.details.mode | bit : rights.details.mode & ~bit) }
            }
        }
    }
}
