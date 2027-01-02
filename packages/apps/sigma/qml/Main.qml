import QtQuick
import "../../shell/kit"
import "../../shell/look/Corner.js" as Corner
import "Menus.js" as Menus

AppWindow {
    id: window
    // As large as its keys ask for: round ones, KEY wide.
    readonly property real side: view.tape ? frame.sideWidth : 0
    function wide(science) { return 2 * view.edge + (science ? 10 : 4) * (view.key + view.gap) - view.gap }
    width: wide(view.science) + side
    height: Corner.BAR + view.head + 5 * (view.key + view.gap) - view.gap + view.edge
    minimumWidth: wide(view.science) * 0.9 + side
    minimumHeight: 360
    keeps: ""                             // it follows from the keys
    heading: ""
    title: "Sigma"
    frame.bare: true
    frame.sideShown: view.tape
    frame.sideWidth: 200
    leading: GlassButton { look: window.frame.barLook; glyph: "panel-left"; on: view.tape; hint: "History"; onClicked: window.choose("tape") }
    tools: GlassButton { id: modes; look: window.frame.barLook; glyph: "calculator"; hint: "Mode"; onClicked: menus.below(modes, Menus.button(view), id => window.choose(id)) }
    function fit() { if (visibility === Window.Windowed) width = wide(view.science) + side }
    function choose(id) {
        switch (id) {
        case "close": return window.close()
        case "copy": return desk.copy(view.line)
        case "paste": return view.pasteWanted()
        case "last": return view.type("ans")
        case "clear": return view.clear()
        case "basic": case "science": view.science = id === "science"; return fit()
        case "tape": view.tape = !view.tape; return fit()
        case "degrees": case "radians": view.degrees = id === "degrees"; return
        case "convert": view.converts = !view.converts; return
        case "forget": view.history = []; return
        }
        if (id.startsWith("constant:")) return view.type(id.slice(9))
        if (id.startsWith("kind:")) { view.measure(id.slice(5)); view.converts = true; return }
        const past = view.history[Number(id.replace("again:", ""))]
        if (past) view.recall(past.sum)
    }
    Component.onCompleted: desk.offer(window, () => JSON.stringify(Menus.all(view)), id => window.choose(id))

    sidebar: Tape { anchors.fill: parent; look: window.look; view: view }

    SigmaView {
        id: view
        anchors { fill: parent; topMargin: window.frame.barHeight }
        look: window.look
        focus: true
        science: desk.remembered("science", "false") === "true"
        degrees: desk.remembered("degrees", "true") === "true"
        history: JSON.parse(desk.remembered("history", "[]"))
        onScienceChanged: desk.remember("science", String(science))
        onDegreesChanged: desk.remember("degrees", String(degrees))
        onHistoryChanged: desk.remember("history", JSON.stringify(history.slice(0, 200)))
        onCopied: text => desk.copy(text)
        onChosen: id => window.choose(id)
        onPasteWanted: view.type(desk.pasted().trim().slice(0, 200))
        onMenuWanted: (item, items, then) => menus.below(item, items, then)
    }
    MenuLayer { id: menus; parent: window.frame; anchors.fill: parent; look: window.frame.sheetLook; onEnded: view.forceActiveFocus() }
    Binding { target: window.frame; property: "sheets"; value: menus.there }
}
