import QtQuick
import Qt.labs.platform as Desktop

// One menu of the desktop, with the menus in it. It is built anew only when it has more or fewer rows: a name or a mark
// that changes is a binding.
Desktop.Menu {
    id: branch                            // not “menu”: an item has a property of that name
    property var list: []
    readonly property string shape: list.map(i => i.line ? "-" : i.items ? ">" : ".").join("")
    signal chosen(string id, var value)

    property Component leaf: Component {
        Desktop.MenuItem {
            property int at: 0
            readonly property var it: branch.list[at] || {}
            text: it.label || ""
            separator: it.line === true
            enabled: it.off !== true && it.heading !== true
            checkable: it.checked !== undefined
            checked: it.checked === true
            shortcut: it.key ? host.keys(it.key) : ""
            onTriggered: branch.chosen(it.id, it.value)
        }
    }
    function build() {
        clear()
        list.forEach((it, at) => {
            if (!it.items) return addItem(leaf.createObject(branch, { at: at }))
            const sub = Qt.createComponent("MenuBranch.qml").createObject(branch)
            sub.list = Qt.binding(() => branch.list[at] && branch.list[at].items || [])
            sub.title = Qt.binding(() => branch.list[at] ? branch.list[at].label : "")
            sub.enabled = Qt.binding(() => !(branch.list[at] && branch.list[at].off))
            sub.chosen.connect((id, value) => branch.chosen(id, value))
            addMenu(sub)
        })
    }
    onShapeChanged: build()
}
