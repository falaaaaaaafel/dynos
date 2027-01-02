import QtQuick
import Quickshell
import "../kit"
import "Share.js" as Share

// An app wants to see the screen: which one, or only one window? (dynos/share-picker asks for the portal and waits at a pipe.)
Scope {
    id: scope
    required property var desk
    property var question: null           // { pipe, screens, windows }

    function ask(pipe, windows, screens) {
        if (!Share.asked(pipe)) return
        if (question) answer("")          // the one before never got an answer
        question = { pipe: pipe, screens: Share.screens(screens), windows: Share.windows(windows) }
    }
    function answer(what) {
        if (!question) return
        Quickshell.execDetached(["timeout", "2", "sh", "-c", "printf '%s\\n' \"$1\" > \"$2\"", "sh", what, question.pipe])
        question = null
    }

    LazyLoader {
        active: scope.question !== null
        component: Sheet {
            id: sheet
            desk: scope.desk
            name: "dynos-share"
            readonly property var things: scope.question ? scope.question.screens.concat(scope.question.windows) : []
            property int current: 0
            buttons: [{ text: "Don't Share", stays: true, run: () => scope.answer("") }, { text: "Share", accent: true, stays: true, run: () => scope.answer(things[current] ? things[current].answer : "") }]
            onCancelled: scope.answer("")
            Component.onCompleted: { show(); list.forceActiveFocus() }

            Column {
                width: 360
                padding: 20
                spacing: 10
                Text { width: 320; text: "An app wants to see your screen"; color: sheet.desk.look.text; font { family: sheet.desk.look.font; pixelSize: 16; weight: Font.DemiBold } }
                Text { width: 320; text: "It sees only what you choose here, until you stop it."; color: sheet.desk.look.text; wrapMode: Text.Wrap; font { family: sheet.desk.look.font; pixelSize: 13 } }
                Item {
                    width: 320
                    height: list.height
                    ListView {
                        id: list
                        width: 320
                        height: Math.min(contentHeight, 300)
                        clip: true
                        model: sheet.things
                        currentIndex: sheet.current
                        focus: true
                        Keys.onUpPressed: sheet.current = Math.max(0, sheet.current - 1)
                        Keys.onDownPressed: sheet.current = Math.min(sheet.things.length - 1, sheet.current + 1)
                        delegate: SideRow {
                            choice: true
                            required property var modelData
                            required property int index
                            readonly property string app: modelData.app === undefined ? "" : sheet.desk.apps.idOf({ class: modelData.app })
                            width: 320
                            look: sheet.desk.look
                            glyph: app === "" ? "monitor" : ""
                            text: app === "" ? Share.nameOf(modelData.name, (Quickshell.screens.find(s => s.name === modelData.name) || {}).model) : modelData.title || sheet.desk.apps.nameOf(app)
                            picture: app === "" ? "" : sheet.desk.apps.iconOf(app)
                            plate: app !== "" && !sheet.desk.apps.ours(app)
                            chosen: sheet.current === index
                            onClicked: sheet.current = index
                        }
                    }
                    Scroller { anchors.fill: list; view: list }
                }
            }
        }
    }
}
