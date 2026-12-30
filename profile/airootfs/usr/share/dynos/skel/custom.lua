-- DynOS default settings. This file is yours; DynoShell never overwrites it.
hl.config({
    input = {
        touchpad = {
            natural_scroll = true,
            tap_to_click = true,
            clickfinger_behavior = true,   -- two fingers = right click, as in macOS
            disable_while_typing = true,
        },
    },
})
-- Swipe with three fingers to switch workspaces. Other gestures: Settings > Mouse & Touchpad.
hl.gesture({ fingers = 3, direction = "horizontal", action = "workspace" })
