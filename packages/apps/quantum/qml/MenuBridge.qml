import QtQuick
import Qt.labs.platform as Desktop

// Hands the menus over to the desktop. Only the desktop draws them: dynOS in its island.
Desktop.MenuBar {
    id: bridge
    property var all: []
    signal chosen(string id, var value)

    property Instantiator rows: Instantiator {
        model: bridge.all.map(m => m.label)
        delegate: MenuBranch { required property int index; required property string modelData; title: modelData; list: bridge.all[index] ? bridge.all[index].items : []; onChosen: (id, value) => bridge.chosen(id, value) }
        onObjectAdded: (index, object) => bridge.insertMenu(index, object)
        onObjectRemoved: (index, object) => bridge.removeMenu(object)
    }
}
