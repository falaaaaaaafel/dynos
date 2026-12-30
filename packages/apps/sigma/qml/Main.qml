import QtQuick
import "../../shell/kit"

AppWindow {
    id: window
    width: view.science ? 560 : 268
    height: 460
    minimumWidth: view.science ? 480 : 240
    minimumHeight: 400
    heading: ""
    title: "Sigma"
    frame.sideShown: view.tape
    frame.sideWidth: 200
    leading: GlassButton { look: window.frame.barLook; glyph: "history"; on: view.tape; hint: "History"; onClicked: view.tape = !view.tape }
    tools: GlassButton { look: window.frame.barLook; glyph: "sigma"; on: view.science; hint: "Scientific"; onClicked: { view.science = !view.science; window.width = view.science ? 560 : 268 } }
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
        onPasteWanted: view.type(desk.pasted().trim().slice(0, 200))
    }
}
