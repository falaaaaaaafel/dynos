.pragma library

// Help > Keyboard Shortcuts: three columns of groups. The third word is how the shortcut is written in hyprland.lua or in
// keys.conf; tests/desktop/shortcuts_test.py looks there whether it exists, and whether one of theirs is missing here.
const COLUMNS = [
    [
        { title: "Apps", rows: [
            ["Search", "⌘Space", "SUPER + space"], ["All apps", "F4", "F4"], ["Menus of the app", "⌥", ""],
            ["Next app", "⌘Tab", "SUPER + Tab"], ["Next window of the app", "⌘`", "SUPER + grave"],
            ["Settings of the app", "⌘,", ""], ["Hide", "⌘H", "SUPER + H"], ["Hide the others", "⌥⌘H", "SUPER + ALT + H"],
            ["Quit", "⌘Q", "SUPER + Q"], ["Force quit", "⌥⌘⎋", "SUPER + ALT + Escape"]] },
        { title: "Trackpad", rows: [
            ["Another desktop", "3 fingers ↔", "fingers = 3, direction = \"horizontal\""], ["Mission Control, app windows", "3 fingers ↕", "fingers = 3, direction = \"vertical\""],
            ["All apps, show desktop", "4 fingers pinch", "fingers = 4, direction = \"pinch\""], ["Control Centre, notifications", "4 fingers ↕", "fingers = 4, direction = \"vertical\""],
            ["Take the window along", "4 fingers ↔", "fingers = 4, direction = \"horizontal\""], ["Move, resize a window", "⌘, ⌥⌘ 3 fingers", "fingers = 3, direction = \"swipe\""],
            ["Zoom the screen", "⌘ 2 fingers pinch", "fingers = 2, direction = \"pinch\""]] }
    ],
    [
        { title: "Windows", rows: [
            ["Halves", "⌃⌘ arrows", "SUPER + CTRL + left"], ["Quarters", "⌃⇧⌘ arrows", "SUPER + CTRL + SHIFT + left"], ["Zoom", "⌥⌘↩", "SUPER + ALT + return"],
            ["Center", "⌥⌘C", "SUPER + ALT + C"], ["Full screen", "⌃⌘F", "SUPER + CTRL + F"], ["Minimize", "⌘M", "SUPER + M"],
            ["Move", "⌘ drag", "SUPER + mouse:272"], ["Resize", "⌘ right drag", "SUPER + mouse:273"]] },
        { title: "Desktops", rows: [
            ["Mission Control", "⌃↑ or F3", "CTRL + up"], ["Windows of the app", "⌃↓", "CTRL + down"], ["Desktop beside this one", "⌃← ⌃→", "CTRL + left"],
            ["Desktop 1 to 9", "⌃1 … ⌃9", "CTRL + 1"], ["Show the desktop", "F11", "F11"], ["Hide or show the Dock", "⌥⌘D", "SUPER + ALT + D"]] }
    ],
    [
        { title: "System", rows: [
            ["Dynio", "fn⌘", ""], ["Files", "⌥⌘Space", "SUPER + ALT + space"], ["Drop-down terminal", "⌃⌘T", "SUPER + CTRL + T"], ["Emoji & symbols", "⌃⌘Space", "SUPER + CTRL + space"],
            ["Picture of the screen", "⇧⌘3", "SUPER + SHIFT + 3"], ["Picture of a part", "⇧⌘4", "SUPER + SHIFT + 4"], ["Record the screen", "⇧⌘5", "SUPER + SHIFT + 5"],
            ["Picture to the clipboard", "add ⌃", "SUPER + SHIFT + CTRL + 3"], ["Lock the screen", "⌃⌘Q", "SUPER + CTRL + Q"], ["Log out", "⇧⌘Q", "SUPER + SHIFT + Q"]] },
        { title: "Text", rows: [
            ["Start, end of the line", "⌘← ⌘→", "super+left"], ["Start, end of the text", "⌘↑ ⌘↓", "super+up"], ["A word further", "⌥← ⌥→", "alt+left"],
            ["Delete the word", "⌥⌫", "alt+backspace"], ["Delete the line", "⌘⌫", "super+backspace"], ["Cancel", "⌘.", "super+period"]] }
    ]
]
