import QtQuick
import Qt.labs.platform as Native
import "Menus.js" as Menus

// The same menus once more, for the menu bar of the desktop. They are never drawn in the window: where no desktop takes
// them, this is not loaded at all.
Native.MenuBar {
    id: bar
    property var space: null
    readonly property string words: space ? JSON.stringify(space.menus) : "[]" // new only when a word, a tick or a shade is
    property string shape: ""
    property var made: []                 // everything that was handed over, in the order of flat()
    onWordsChanged: soon.start()
    // Qt numbers shortcuts from -1 on, and a menu takes -1 for "none": it would leave the very first one behind when it goes,
    // and the next key would crash. So the first one belongs to nobody, on a key that no keyboard has.
    property Shortcut first: Shortcut { sequence: "F35" }
    property Timer soon: Timer { interval: 0; onTriggered: bar.hand(JSON.parse(bar.words)) }

    function flat(items) { return items.reduce((all, i) => all.concat([i], i.items ? flat(i.items) : []), []) }
    function hand(menus) {
        const all = flat(menus), now = JSON.stringify(all.map(i => [i.id, i.key, !!i.line, !!i.items]))
        if (now === shape) return all.forEach((i, n) => say(made[n], i)) // the desktop hears only what is different
        shape = now
        clear()
        made.forEach(m => m.destroy())
        made = []
        menus.forEach(m => addMenu(fill(m)))
    }
    function fill(m) {
        const menu = shelf.createObject(bar)
        made.push(menu)
        say(menu, m)
        for (const i of m.items) {
            if (i.items) { menu.addMenu(fill(i)); continue }
            const item = line.createObject(menu, { separator: i.line === true, checkable: i.checked !== undefined, shortcut: Menus.standard(i.key), what: i.id || "" })
            made.push(item)
            say(item, i)
            menu.addItem(item)
        }
        return menu
    }
    function say(one, i) {
        if (i.items) one.title = i.title || i.label; else { one.text = i.label || ""; one.checked = i.checked === true }
        one.enabled = !i.off
    }
    property Component shelf: Component { Native.Menu {} }
    property Component line: Component { Native.MenuItem { property string what: ""; onTriggered: bar.space.ordered(what) } }
}
