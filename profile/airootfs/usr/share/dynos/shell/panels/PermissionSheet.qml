import QtQuick
import Quickshell
import "../kit"
import "../look"
import "Permission.js" as Permission

// The question of one permission: which app, what for, a password or a finger. It is made when it is asked and gone after.
// `flow` is what Quickshell's PolkitAgent has of it (AuthFlow).
Sheet {
    id: sheet
    required property var flow
    property int uid: -1                  // of the person who is there
    readonly property var wish: Permission.of(flow ? flow.actionId : "", flow ? flow.message : "")
    readonly property var entry: wish.app === "" ? null : desk.apps.entryOf(wish.app)
    readonly property string app: entry ? entry.name : wish.program ? wish.app : "dynOS"
    readonly property string other: flow && flow.selectedIdentity && !flow.selectedIdentity.isGroup && uid >= 0 && Number(flow.selectedIdentity.id) !== uid ? flow.selectedIdentity.displayName || flow.selectedIdentity.name : ""

    property bool touch: false
    property string note: ""
    property bool waits: false            // for the answer to a password
    property string early: ""             // typed before it was asked for; it goes there in a moment

    name: "dynos-permission"
    buttons: [{ text: "Cancel", stays: true, run: deny }, { text: "Allow", accent: true, stays: true, run: allow }]
    onCancelled: deny()

    function deny() { early = ""; field.take(); if (flow) flow.cancelAuthenticationRequest() }
    function allow() {
        if (!flow || waits || !field.filled) return
        waits = true
        note = ""
        if (flow.isResponseRequired) flow.submit(field.take())
        else early = field.take()
    }
    function hear() {
        if (!flow || !flow.supplementaryMessage) return
        const said = Permission.heard(flow.supplementaryMessage, flow.supplementaryIsError)
        if (said.touch !== undefined) touch = said.touch
        if (said.shake) refuse()
        if (said.note !== "") note = said.note
    }
    function begin() {
        const mine = flow ? Permission.chosen(flow.identities, uid) : null
        if (mine && mine !== flow.selectedIdentity) flow.selectedIdentity = mine
        hear()
        show()
        field.input.forceActiveFocus()
    }
    onFlowChanged: if (flow && open) { early = ""; field.take(); touch = false; note = ""; waits = false; begin() }   // the next one in the row
    Component.onCompleted: begin()

    Connections {
        target: sheet.flow
        function onIsResponseRequiredChanged() {
            if (!sheet.flow.isResponseRequired || sheet.early === "") return
            const words = sheet.early
            sheet.early = ""
            sheet.flow.submit(words)
        }
        function onSupplementaryMessageChanged() { sheet.hear() }
        function onAuthenticationFailed() {           // and Quickshell asks again by itself
            if (!sheet.waits) return
            sheet.early = ""
            sheet.waits = false
            sheet.refuse()
            field.input.forceActiveFocus()
            if (sheet.note === "") sheet.note = "That password is not right. Try again."
        }
    }

    Column {
        width: 340
        padding: 24
        spacing: 6
        AppIcon {
            x: 24
            width: 56
            height: 56
            plate: !!sheet.entry && !sheet.desk.apps.ours(sheet.entry.id)
            dark: sheet.desk.look.dark
            source: sheet.entry ? sheet.desk.apps.iconOf(sheet.entry.id) : sheet.wish.program ? Quickshell.iconPath("application-x-executable") : Qt.resolvedUrl(sheet.desk.look.dark ? "../look/logo.svg" : "../look/logo-dark.svg")
        }
        Text { width: 292; text: sheet.app + " wants to " + sheet.wish.what + "."; textFormat: Text.PlainText; color: sheet.desk.look.text; wrapMode: Text.Wrap; font { family: sheet.desk.look.font; pixelSize: 16; weight: Font.DemiBold } }
        Text { width: 292; text: Permission.how(sheet.touch, sheet.other); textFormat: Text.PlainText; color: sheet.desk.look.text; wrapMode: Text.Wrap; font { family: sheet.desk.look.font; pixelSize: 13 } }
        Item { width: 1; height: 4 }
        PasswordField { id: field; width: 292; look: sheet.desk.plain; focus: true; enabled: !sheet.waits; touch: sheet.touch && !sheet.other; shown: sheet.flow ? sheet.flow.responseVisible : false; hint: Permission.hint(sheet.flow ? sheet.flow.inputPrompt : ""); onSubmitted: sheet.allow() }
        Text { width: 292; visible: text !== ""; text: sheet.note; textFormat: Text.PlainText; color: sheet.desk.look.quiet; wrapMode: Text.Wrap; font { family: sheet.desk.look.font; pixelSize: 13 } }
    }
}
