import QtQuick
import "../shell/kit"
import "../shell/look"
import "../apps/installer"

// The six pages of the installer, three light and three dark.
Rectangle {
    id: scene
    implicitWidth: 2100
    implicitHeight: 1080
    color: "#8fb4e8"
    component Fake: QtObject {
        property var places: [
            { id: "a", size: 100e9, erase: [], contents: [], picture: [{ name: "macOS", size: 134.7e9, kind: "macos" }, { name: "UNTITLED", size: 16e9, kind: "other" }, { name: "dynOS", size: 100e9, kind: "dynos" }] },
            { id: "b", size: 116e9, erase: ["/dev/x3"], contents: ["UNTITLED (exfat)", "free space"], picture: [{ name: "macOS", size: 134.7e9, kind: "macos" }, { name: "dynOS", size: 116e9, kind: "dynos" }] }]
        property bool looking: false
        property bool working: false
        property bool plugged: true
        property real done: 0.42
        property string step: "Copying dynOS"
        property int left: 6
        property var zones: [{ id: "Asia/Jakarta", city: "Jakarta", country: "Indonesia", offset: "GMT+7", label: "Jakarta, GMT+7" }, { id: "Asia/Tokyo", city: "Tokyo", country: "Japan", offset: "GMT+9", label: "Tokyo, GMT+9" }]
        property string zone: "Asia/Jakarta"
        function zonesFor(words, most) { return zones }
        signal over(bool good, string why)
        function look() {}
        function accountFor(n) { return n.toLowerCase().split(" ")[0] }
        function nameFits(n) { return n !== "" }
        function accountFits(n) { return n !== "" }
        function begin() {}
    }
    component Desk: AppFrame {
        id: frame
        property int page: 0
        property bool dark: false
        property alias view: view
        width: 680
        height: 520
        look: Look { dark: frame.dark }
        sideShown: false
        InstallerView { id: view; anchors { fill: parent; topMargin: frame.barHeight } look: frame.look; setup: Fake {} }
    }
    Repeater {
        id: all
        model: 6
        Desk { required property int index; x: 10 + index % 3 * 700; y: 10 + Math.floor(index / 3) * 540; page: index; dark: index > 2 }
    }
    property bool begun: false
    function fields(of, found) { for (const c of of.children) { if (c.secret !== undefined && c.input) found.push(c); fields(c, found) } return found }
    function at(t) {
        if (begun) return
        begun = true
        for (let i = 1; i < 6; ++i) {
            const v = all.itemAt(i).view, f = fields(v, [])
            f[0].text = "Ada Lovelace"; f[2].text = f[3].text = "analytical"
            if (i === 3) v.choice = 1
            v.good = true
            v.go(i)
        }
    }
}
