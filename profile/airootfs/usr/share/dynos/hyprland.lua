-- What dynOS sets up in the compositor: the look of windows, their motion, the shortcuts and gestures of a Mac.
-- ~/.config/dynoshell/custom.lua loads this and is yours: what you write there comes after it, and stays.

local function say(name, phase, amount) hl.dispatch(hl.dsp.event(string.format("dynos-gesture %s %s %.4f", name, phase, amount or 0))) end
local function ask(name, amount) return function() say(name, "do", amount) end end -- the desktop does it (shell/shell.qml)
local function dynoshell(words) return hl.dsp.exec_cmd("qs -c dynoshell ipc call " .. words) end

-- Look: corners after look/Corner.js, liquid glass after dynos/liquidglass.glsl ------------------------------------
hl.config({
    general = { gaps_in = 4, gaps_out = 8, border_size = 0, resize_on_border = true, extend_border_grab_area = 12 },
    decoration = {
        rounding = 32, -- as deep as a circle of 32 px, whatever the power (dynos/Corner.hpp)
        rounding_power = 3.022,
        shadow = { enabled = true, range = 36, render_power = 3, color = "rgba(00000070)", color_inactive = "rgba(00000040)", offset = { 0, 9 } },
        blur = { enabled = true, size = 6, passes = 3, variant = 8, contrast = 1, brightness = 1, vibrancy = 0, noise = 0.004 },
    },
    input = {
        follow_mouse = 2, -- the wheel goes to what is below the pointer, the keyboard to what was clicked
        touchpad = { natural_scroll = true, tap_to_click = true, clickfinger_behavior = true, disable_while_typing = true },
    },
    gestures = { workspace_swipe_distance = 500, workspace_swipe_cancel_ratio = 0.3, workspace_swipe_min_speed_to_force = 20 },
    misc = { animate_manual_resizes = false, animate_mouse_windowdragging = false, focus_on_activate = true },
    binds = { workspace_back_and_forth = false },
})

-- Motion: `newton` is a spring whose weight the compositor takes from the size of each window (dynos/Throw.cpp) ------
hl.curve("newton", { type = "spring", mass = 1, stiffness = 225, damping = 24.6 })
hl.curve("light", { type = "bezier", points = { { 0.3, 0 }, { 0.3, 1 } } })
hl.animation({ leaf = "windows", enabled = true, speed = 4, spring = "newton" })
hl.animation({ leaf = "windowsIn", enabled = true, speed = 4, spring = "newton", style = "popin 80%" })
hl.animation({ leaf = "windowsOut", enabled = true, speed = 1.6, bezier = "light", style = "popin 92%" })
hl.animation({ leaf = "fade", enabled = true, speed = 1.6, bezier = "light" })
hl.animation({ leaf = "workspaces", enabled = true, speed = 4, spring = "newton", style = "slide" })
hl.animation({ leaf = "layers", enabled = false }) -- the desktop moves its panels itself

-- Windows float, as on a Mac -------------------------------------------------------------------------------------
hl.window_rule({ name = "dynos-floating", match = { class = ".+" }, float = true })
hl.window_rule({ name = "dynos-drop", match = { class = "org\\.dynos\\.Quantum", title = "Drop-down Quantum" }, pin = true, move = { "monitor_w*0.14", 52 } })

-- Shortcuts ------------------------------------------------------------------------------------------------------
-- ⌘ and a letter goes to the app (keys.conf); what is bound here belongs to the desktop.
local function bind(keys, what, more) hl.bind(keys, what, more or {}) end
bind("SUPER + Tab", ask("tab", 1), { repeating = true })
bind("SUPER + SHIFT + Tab", ask("tab", -1), { repeating = true })
bind("SUPER + grave", ask("nextWindow", 1))
bind("SUPER + SHIFT + grave", ask("nextWindow", -1))
bind("SUPER + Q", ask("quit"))
bind("SUPER + H", ask("hide"))
bind("SUPER + ALT + H", ask("hideOthers"))
bind("SUPER + M", ask("minimize"))
bind("SUPER + ALT + D", ask("dockHides"))
bind("SUPER + ALT + Escape", ask("forceQuit"))
bind("SUPER + SHIFT + Q", ask("logOut"))
bind("SUPER + CTRL + Q", ask("lock"))
bind("SUPER + CTRL + F", ask("fullScreen"))
bind("SUPER + CTRL + space", ask("emoji"))
bind("SUPER + space", dynoshell("island toggle spotlight"))
bind("SUPER + ALT + space", hl.dsp.exec_cmd("dynos-vault"))
bind("SUPER + CTRL + T", hl.dsp.exec_cmd("dynos-quantum --drop")) -- a terminal that comes and goes
bind("SUPER + SHIFT + 3", dynoshell("capture screen"))
bind("SUPER + SHIFT + 4", dynoshell("capture area"))
bind("SUPER + SHIFT + 5", dynoshell("capture bar"))
bind("SUPER + SHIFT + CTRL + 3", dynoshell("capture screenCopy"))
bind("SUPER + SHIFT + CTRL + 4", dynoshell("capture areaCopy"))
bind("CTRL + up", ask("mission"))
bind("CTRL + down", ask("app"))
bind("CTRL + left", hl.dsp.focus({ workspace = "r-1" }))
bind("CTRL + right", hl.dsp.focus({ workspace = "r+1" }))
for i = 1, 9 do bind("CTRL + " .. i, hl.dsp.focus({ workspace = i })) end
bind("F11", ask("desktop"))
bind("F3", ask("mission"))
bind("F4", ask("apps"))

-- Tiling: ⌃⌘ and an arrow for halves, with ⇧ for quarters, ⌥⌘ and a key for the rest
local places = { left = "0,0,0.5,1", right = "0.5,0,0.5,1", up = "0,0,1,0.5", down = "0,0.5,1,0.5" }
for key, place in pairs(places) do bind("SUPER + CTRL + " .. key, ask("place-" .. place)) end
local corners = { left = "0,0,0.5,0.5", up = "0.5,0,0.5,0.5", right = "0.5,0.5,0.5,0.5", down = "0,0.5,0.5,0.5" }
for key, place in pairs(corners) do bind("SUPER + CTRL + SHIFT + " .. key, ask("place-" .. place)) end
bind("SUPER + ALT + return", ask("zoom"))
bind("SUPER + ALT + C", ask("center"))
bind("SUPER + mouse:272", hl.dsp.window.drag(), { mouse = true })
bind("SUPER + mouse:273", hl.dsp.window.resize(), { mouse = true })

-- The trackpad ---------------------------------------------------------------------------------------------------
-- What follows the fingers gets every step of them; `far` is how many of the trackpad's units are all the way.
local function follows(name, far, travel)
    local gone = 0
    return {
        start = function() gone = 0; say(name, "start") end,
        update = function(e) gone = travel(e, gone); say(name, "update", gone / far) end,
        finish = function() say(name, "end", gone / far) end,
    }
end
-- Once, in the direction in which the fingers went.
local function flick(before, after, axis)
    local gone = 0
    return {
        start = function() gone = 0 end,
        update = function(e) gone = gone + (e.delta and e.delta[axis] or 0) end,
        finish = function() if gone < -40 then before() elseif gone > 40 then after() end end,
    }
end
local function up(e, gone) return gone - (e.delta and e.delta.y or 0) end

-- One that is chosen in DynoShell's settings stays: two for the same fingers would be an error.
local chosen = io.open((os.getenv("XDG_CONFIG_HOME") or os.getenv("HOME") .. "/.config") .. "/dynoshell/input-options.lua")
local theirs = chosen and chosen:read("*a") or ""
if chosen then chosen:close() end
local function gesture(g)
    if g.mods or not theirs:find(string.format("fingers = %d, direction = %q", g.fingers, g.direction), 1, true) then hl.gesture(g) end
end
gesture({ fingers = 3, direction = "horizontal", action = "workspace" })
gesture({ fingers = 3, direction = "vertical", action = follows("vertical", 320, up) })
gesture({ fingers = 4, direction = "pinch", action = follows("pinch", 1, function(e) return (e.scale or 1) - 1 end) })
gesture({ fingers = 4, direction = "vertical", action = flick(function() hl.dispatch(dynoshell("island toggle control-centre")) end, function() hl.dispatch(dynoshell("island toggle notifications")) end, "y") })
gesture({ fingers = 4, direction = "horizontal", action = flick(function() hl.dispatch(hl.dsp.window.move({ workspace = "r+1" })) end, function() hl.dispatch(hl.dsp.window.move({ workspace = "r-1" })) end, "x") })
gesture({ fingers = 3, direction = "swipe", mods = "SUPER", action = "move" })
gesture({ fingers = 3, direction = "swipe", mods = "SUPER ALT", action = "resize" })
gesture({ fingers = 2, direction = "pinch", mods = "SUPER", action = "cursor_zoom", mode = "live" })
