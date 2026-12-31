.pragma library

// The Mac's way to take back what was typed: ⌘⌫ everything before the cursor, ⌥⌫ the word before it. Qt knows neither on
// Linux. The menu bar of the desktop is asked first, and there ⌘⌫ means the file, so the field has to claim the key.
function listen(input, keys) {
    keys.shortcutOverride.connect(e => { if (reach(e, input) >= 0) e.accepted = true })
    keys.pressed.connect(e => {
        const from = reach(e, input)
        if (from < 0) return
        e.accepted = true
        if (input.selectedText) input.remove(input.selectionStart, input.selectionEnd)
        else input.remove(from, input.cursorPosition)
    })
}
// Where the deleting begins; -1 where the key is another one.
function reach(e, input) {
    if (e.key !== Qt.Key_Backspace) return -1
    if (e.modifiers === Qt.ControlModifier || e.modifiers === Qt.MetaModifier) return 0
    return e.modifiers === Qt.AltModifier ? input.text.slice(0, input.cursorPosition).search(/[^\s./_-]*[\s./_-]*$/) : -1
}
