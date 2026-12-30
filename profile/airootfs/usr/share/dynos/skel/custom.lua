-- Setelan awal DynOS. File ini milik Anda; DynoShell tidak pernah menimpanya.
hl.config({
    input = {
        touchpad = {
            natural_scroll = true,
            tap_to_click = true,
            clickfinger_behavior = true,   -- dua jari = klik kanan, seperti macOS
            disable_while_typing = true,
        },
    },
})
-- Geser tiga jari untuk pindah workspace. Gestur lain: Settings > Mouse & Touchpad.
hl.gesture({ fingers = 3, direction = "horizontal", action = "workspace" })
