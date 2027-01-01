import QtQuick
import "../../shell/kit"
import "Menus.js" as Menus

AppWindow {
    id: window
    width: view.science ? 560 : 268
    height: 472
    minimumWidth: view.science ? 480 : 240
    minimumHeight: 412
    heading: ""
    title: "Sigma"
    frame.sideShown: view.tape
    frame.sideWidth: 200
    leading: GlassButton { look: window.frame.barLook; glyph: "history"; on: view.tape; hint: "History"; onClicked: view.tape = !view.tape }
    tools: GlassButton { look: window.frame.barLook; glyph: "sigma"; on: view.science; hint: "Scientific"; onClicked: window.choose(view.science ? "basic" : "science") }
    function choose(id) {
        switch (id) {
        case "close": return window.close()
        case "copy": return desk.copy(view.line)
        case "paste": return view.pasteWanted()
        case "last": return view.type("ans")
        case "clear": return view.clear()
        case "basic": case "science":
            view.science = id === "science"
            window.width = view.science ? 560 : 268
            return
        case "tape": view.tape = !view.tape; return
        case "degrees": case "radians": view.degrees = id === "degrees"; return
        case "forget": view.history = []; return
        }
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
    }
}
