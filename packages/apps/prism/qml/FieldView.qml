pragma ComponentBehavior: Bound
import QtQuick
import "../../shell/look"
import "Typing.js" as Typing

// A field of a form, where it is on the page. What it holds is drawn with the page; only the one that is written in is a line of its own.
FocusScope {
    id: field
    required property var modelData
    required property Item page
    required property var look
    readonly property var f: modelData
    readonly property real k: page.k
    readonly property bool writes: f.kind === "text" || f.kind === "choice" && f.editable
    readonly property bool may: !f.fixed && page.folio.facts.mayFill !== false
    function set(value) { page.folio.setField(page.leaf, f.id, value) }
    function press() {
        if (!may) return
        forceActiveFocus()
        if (f.kind === "tick") set(f.value !== true)
        else if (f.kind === "radio") set(true)
        else if (f.kind === "signature") page.stage.space.run("sign")
        else if (f.kind === "choice" && !f.editable) offer()
    }
    function offer() {                    // what may be chosen: by numbers, or as text where one may also write
        const p = mapToItem(null, 0, height + 4), now = f.editable ? [] : f.value || []
        page.stage.space.popup(f.choices.map((c, i) => ({ label: String(c) || " ", id: String(i), checked: f.editable ? f.value === c : now.indexOf(i) >= 0 })), p.x, p.y, id => {
            const i = Number(id)
            field.set(f.editable ? f.choices[i] : !f.several ? [i] : now.indexOf(i) >= 0 ? now.filter(c => c !== i) : now.concat([i]))
        })
    }
    x: f.x * k
    y: f.y * k
    width: f.width * k
    height: f.height * k
    visible: f.kind !== "button"
    activeFocusOnTab: may && visible
    Accessible.role: writes ? Accessible.EditableText : f.kind === "tick" ? Accessible.CheckBox : f.kind === "radio" ? Accessible.RadioButton : Accessible.ComboBox
    Accessible.name: f.label
    Keys.onSpacePressed: e => { if (writes) e.accepted = false; else press() }
    onActiveFocusChanged: if (activeFocus) page.stage.reveal(page.at, Qt.rect(f.x, f.y, f.width, f.height))

    Rectangle { anchors.fill: parent; visible: field.may; color: Qt.alpha(field.look.accent, over.hovered || field.activeFocus ? 0.16 : 0.09); border { width: field.activeFocus ? Math.max(1.5, 1.2) : 0; color: field.look.accent } }
    HoverHandler { id: over; cursorShape: field.writes ? Qt.IBeamCursor : Qt.PointingHandCursor }
    TapHandler { enabled: !field.writes && field.may; onTapped: field.press() }
    Glyph {
        visible: field.may && field.f.kind === "choice" && field.f.editable && over.hovered
        z: 1
        anchors { right: parent.right; rightMargin: 3; verticalCenter: parent.verticalCenter }
        name: "chevron-down"
        size: Math.min(14, field.height * 0.7)
        color: "#1d1d1f"
        TapHandler { onTapped: field.offer() }
    }
    Loader {
        active: field.writes && field.may && !field.f.lines
        anchors.fill: parent
        sourceComponent: TextInput {
            id: line
            focus: true
            clip: true
            leftPadding: 2 * field.k
            rightPadding: leftPadding
            verticalAlignment: TextInput.AlignVCenter
            horizontalAlignment: [TextInput.AlignLeft, TextInput.AlignHCenter, TextInput.AlignRight][field.f.align || 0]
            echoMode: field.f.secret ? TextInput.Password : TextInput.Normal
            maximumLength: field.f.most > 0 ? field.f.most : 32767
            text: String(field.f.value || "")
            opacity: activeFocus ? 1 : 0          // else the page itself shows it
            color: "#1d1d1f"
            selectByMouse: true
            selectionColor: field.look.accent
            font { family: field.look.font; pixelSize: Math.max(1, (field.f.size > 0 ? field.f.size : Math.min(12, field.f.height * 0.7)) * field.k) }
            function keep() { if (text !== String(field.f.value || "")) field.set(text) }
            onEditingFinished: keep()
            onActiveFocusChanged: if (activeFocus) selectAll()
            Component.onCompleted: Typing.listen(line, line.Keys)
            Rectangle { z: -1; anchors { fill: parent; margins: 1 } visible: parent.activeFocus; color: "#ffffff" }
        }
    }
    Loader {
        active: field.writes && field.may && field.f.lines === true
        anchors.fill: parent
        sourceComponent: TextEdit {
            id: lines
            focus: true
            clip: true
            padding: 2 * field.k
            wrapMode: TextEdit.Wrap
            text: String(field.f.value || "")
            opacity: activeFocus ? 1 : 0
            color: "#1d1d1f"
            selectByMouse: true
            selectionColor: field.look.accent
            font { family: field.look.font; pixelSize: Math.max(1, (field.f.size > 0 ? field.f.size : 12) * field.k) }
            Keys.onTabPressed: nextItemInFocusChain(true).forceActiveFocus()
            Keys.onEscapePressed: field.page.stage.forceActiveFocus()
            function keep() { if (text !== String(field.f.value || "")) field.set(text) }
            onActiveFocusChanged: if (!activeFocus) keep()
            Component.onDestruction: if (activeFocus) keep()
            Rectangle { z: -1; anchors { fill: parent; margins: 1 } visible: parent.activeFocus; color: "#ffffff" }
        }
    }
}
