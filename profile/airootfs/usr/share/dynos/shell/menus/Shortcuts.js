.pragma library

// Help > Keyboard Shortcuts: three columns of groups. The third word is how the shortcut is written in hyprland.lua or in
// keys.conf; tests/desktop/shortcuts_test.py looks there whether it exists, and whether one of theirs is missing here.
const COLUMNS = [
    [
        { title: "Apps", rows: [
            ["Horizon", "⌘Space F4", "SUPER + space"], ["Menus of the app", "⌥", ""],
            ["Next app", "⌘Tab", "SUPER + Tab"], ["Next window of the app", "⌘`", "SUPER + grave"],
            ["Settings of the app", "⌘,", ""], ["Hide", "⌘H", "SUPER + H"], ["Hide the others", "⌥⌘H", "SUPER + ALT + H"],
            ["Quit", "⌘Q", "SUPER + Q"], ["Force quit", "⌥⌘⎋", "SUPER + ALT + Escape"]] },
        { title: "Trackpad", rows: [
            ["Drag, select text", "3 fingers", "drag_3fg = 1"], ["Move, resize a window", "⌘, ⌥⌘ 3 fingers", "SUPER + ALT + mouse:272"],
            ["Another desktop", "4 fingers ↔", "fingers = fingers, direction = \"horizontal\", action"], ["Mission Control, app windows", "4 fingers ↕", "follows(\"vertical\", far"],
            ["Horizon, show desktop", "5 or 4 fingers pinch", "fingers = 5, direction = \"pinch\""], ["Take the window along", "⌘ 4 fingers ↔", "fingers = fingers, direction = \"horizontal\", mods = \"SUPER\""],
            ["Control Center, notifications", "⌘ 4 fingers ↕", "fingers = fingers, direction = \"vertical\", mods = \"SUPER\""],
            ["Magnify the screen", "⌘ 2 fingers pinch", "fingers = 2, direction = \"pinch\""]] }
    ],
    [
        { title: "Windows", rows: [
            ["Halves", "⌃⌘ arrows", "SUPER + CTRL + left"], ["Quarters", "⌃⇧⌘ arrows", "SUPER + CTRL + SHIFT + left"],
            ["Thirds", "⌃⌘1 ⌃⌘2 ⌃⌘3", "SUPER + CTRL + 1"], ["Two thirds", "⌃⌘4 ⌃⌘5", "SUPER + CTRL + 4"], ["Zoom", "⌥⌘↩", "SUPER + ALT + return"],
            ["Center", "⌥⌘C", "SUPER + ALT + C"], ["Full screen", "⌃⌘F", "SUPER + CTRL + F"], ["Minimize", "⌘M", "SUPER + M"],
            ["Move", "⌘ drag", "SUPER + mouse:272"], ["Resize", "⌘ right drag", "SUPER + mouse:273"]] },
        { title: "Desktops", rows: [
            ["Mission Control", "F3", "F3"], ["Windows of the app", "⌃↓", "CTRL + down"], ["Desktop beside this one", "⌃← ⌃→", "CTRL + left"],
            ["Desktop 1 to 9", "⌃1 … ⌃9", "CTRL + 1"], ["Show the desktop", "F11", "F11"], ["Hide or show the Dock", "⌥⌘D", "SUPER + ALT + D"],
            ["The Island with the keys", "⌃⌘I", "SUPER + CTRL + I"], ["Hide or show the Island", "⌃⇧⌘I", "SUPER + CTRL + SHIFT + I"]] },
        { title: "Pictures", rows: [
            ["Picture of the screen", "⇧⌘3", "SUPER + SHIFT + 3"], ["Picture of a part", "⇧⌘4", "SUPER + SHIFT + 4"], ["Record the screen", "⇧⌘5", "SUPER + SHIFT + 5"],
            ["Picture to the clipboard", "add ⌥", "SUPER + SHIFT + ALT + 3"], ["Copy text from the screen", "⇧⌘2", "SUPER + SHIFT + 2"], ["Copy a color", "⇧⌥⌘C", "SUPER + SHIFT + ALT + C"]] }
    ],
    [
        { title: "System", rows: [
            ["Dynio", "fn⌘", ""], ["Files", "⌥⌘Space", "SUPER + ALT + space"], ["Drop-down terminal", "⌥⌘T", "SUPER + ALT + T"], ["Emoji & symbols", "⌃⌘Space", "SUPER + CTRL + space"],
            ["Quick note", "⌥⌘N", "SUPER + ALT + N"], ["Magnify the screen", "⌥⌘+ ⌥⌘−", "SUPER + ALT + equal"], ["Magnifier on and off", "⌥⌘8", "SUPER + ALT + 8"], ["Lock the screen", "⌥⌘Q", "SUPER + ALT + Q"], ["Log out", "⇧⌘Q", "SUPER + SHIFT + Q"]] },
        { title: "Text", rows: [
            ["Start, end of the line", "⌘← ⌘→", "super+left"], ["Start, end of the text", "⌘↑ ⌘↓", "super+up"], ["A word further", "⌥← ⌥→", "alt+left"],
            ["Delete the word", "⌥⌫", "alt+backspace"], ["Delete the line", "⌘⌫", "super+backspace"], ["Cancel", "⌘.", "super+period"],
            ["Paste without its look", "⇧⌥⌘V", "SUPER + SHIFT + ALT + V"], ["Dictate, while held", "⇧⌘Space", "SUPER + SHIFT + space"], ["Fix, shorten, translate", "⇧⌥⌘W", "SUPER + SHIFT + ALT + W"]] }
    ]
]
