-- What dynOS sets up in the compositor: the look of windows, their motion, the shortcuts and gestures of a Mac.
-- DynoShell's hyprland.lua (packages/dynoshell/island.patch) runs this first, then what was chosen in Settings, and then
-- the function that this returns: so a choice counts, and the shortcuts know which gestures were chosen. Last of all comes
-- ~/.config/dynoshell/custom.lua, which is yours.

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
        -- popups: behind the menus of our own apps too (kit/MenuPop.qml), wherever they are not wholly clear. Those of other apps are opaque and hide it.
        blur = { enabled = true, size = 2, passes = 2, variant = 8, contrast = 1, brightness = 1, vibrancy = 0, noise = 0.004, popups = true, popups_ignorealpha = 0 },
    },
    input = {
        natural_scroll = true, -- as on a Mac, with a mouse too
        follow_mouse = 2, -- the wheel goes to what is below the pointer, the keyboard to what was clicked
        -- Three fingers hold and drag (dynos/Hand.cpp), and nothing else does: a tap followed by a touch is a click and a movement. Without
        -- that wait for a second touch, a tap is also a click at once, and not 0.2 s later.
        touchpad = { natural_scroll = true, tap_to_click = true, tap_and_drag = false, drag_lock = 0, clickfinger_behavior = true, disable_while_typing = true, drag_3fg = 1 },
    },
    -- 500 units of the trackpad (4 cm) are a whole desktop. What a swipe does is in dynos/Spaces.hpp: where it lands, how fast it goes on.
    gestures = { workspace_swipe_distance = 500, workspace_swipe_direction_lock = false },
    -- Nothing on the screen but dynOS: no news and no questions of the compositor.
    ecosystem = { no_update_news = true, no_donation_nag = true },
    xwayland = { force_zero_scaling = true }, -- X11 apps, Windows apps among them, draw every dot of the screen (dynos.patch says how many)
    render = { new_render_scheduling = true }, -- a picture that is late does not cost the next one its turn: three buffers, only when they are needed
    misc = { key_press_enables_dpms = true, mouse_move_enables_dpms = true, animate_manual_resizes = false, animate_mouse_windowdragging = false, focus_on_activate = true, disable_hyprland_guiutils_check = true, enable_anr_dialog = false,
        allow_session_lock_restore = true }, -- a lock screen that dies is started again, and the session stays locked meanwhile
    binds = { workspace_back_and_forth = false, drag_threshold = 4 }, -- less is a ⌘-click, and goes to the app (dynos/Hand.cpp)
})

-- Motion: `newton` is a spring whose weight the compositor takes from the size of each window (dynos/Throw.cpp) ------
hl.curve("newton", { type = "spring", mass = 1, stiffness = 625, damping = 50 })
hl.curve("spaces", { type = "spring", mass = 1, stiffness = 1225, damping = 70 }) -- ω = 35/s and ζ = 1: a desktop does not swing over its place (dynos/Spaces.hpp)
hl.curve("light", { type = "bezier", points = { { 0.3, 0 }, { 0.3, 1 } } })
hl.animation({ leaf = "windows", enabled = true, speed = 4, spring = "newton" })
hl.animation({ leaf = "windowsIn", enabled = true, speed = 4, spring = "newton", style = "popin 80%" })
hl.animation({ leaf = "windowsOut", enabled = true, speed = 1, bezier = "light", style = "popin 92%" })
hl.animation({ leaf = "fade", enabled = true, speed = 1, bezier = "light" })
hl.animation({ leaf = "workspaces", enabled = true, speed = 4, spring = "spaces", style = "slide" })
hl.animation({ leaf = "layers", enabled = false }) -- the desktop moves its panels itself
hl.layer_rule({ name = "dynoshell-prompter", match = { namespace = "^(dynoshell-prompter)$" }, no_screen_share = true }) -- who shares the screen does not show what they read
hl.layer_rule({ name = "dynos-panels", match = { namespace = "dynos-.*" }, no_anim = true }) -- nor fade: a menu, a sheet, Horizon fade by themselves (shell/physics/Morph.js)

-- Mission Control ------------------------------------------------------------------------------------------------
-- It moves pictures of the windows (shell/panels/Mission.qml), and the compositor leaves the windows out for as long as it is there
-- (packages/hyprland/dynos/Overview.hpp). On the empty desktop they would still take the clicks.
local through = hl.window_rule({ name = "dynos-through", match = { class = ".*" }, no_focus = true, enabled = false })
function DYNOS_THROUGH(yes) through:set_enabled(yes) end
hl.on("layer.closed", function(layer) if layer.namespace == "dynos-mission" then through:set_enabled(false) end end)

-- Windows float, as on a Mac -------------------------------------------------------------------------------------
hl.window_rule({ name = "dynos-floating", match = { class = ".+" }, float = true })
hl.window_rule({ name = "dynos-drop", match = { class = "org\\.dynos\\.Quantum", title = "Drop-down Quantum" }, pin = true, move = { "monitor_w*0.14", 52 } })
-- A film out of a page stays in sight on every desktop, above the Dock at the right, and keeps its shape (dynos/Room.hpp).
hl.window_rule({ name = "dynos-picture", match = { title = "Picture[- ]in[- ][Pp]icture" }, tag = "+dynos-picture", float = true, pin = true, keep_aspect_ratio = true,
    no_initial_focus = true, move = { "monitor_w-window_w-20", "monitor_h-window_h-96" } })

-- GTK apps that lie on glass as ours do (gtk/glass.css, one file for each in gtk/glass): they know the corner and keep away from it,
-- so they get no room (dynos/Room.cpp).
hl.window_rule({ name = "dynos-own-glass", match = { class = "^(org\\.gnome\\.Maps|org\\.gnome\\.Resources|org\\.gnome\\.SimpleScan|org\\.gnome\\.Snapshot|org\\.gnome\\.TextEditor|org\\.gnome\\.World\\.Iotas|org\\.gnome\\.World\\.PikaBackup|org\\.gnome\\.clocks|org\\.gnome\\.font-viewer)$" }, tag = "+dynos-own-glass" })

-- Firefox is solid: the glass behind it cannot be seen, and took more than half of the work of an Iris Plus 645.
hl.window_rule({ name = "dynos-solid", match = { class = "^firefox$" }, no_blur = true })

DYNOS_GESTURES = nil -- Settings may say it (InputSettings.js)
return function()

-- Shortcuts ------------------------------------------------------------------------------------------------------
-- ⌘ and a letter goes to the app (keys.conf); what is bound here belongs to the desktop. Control is only used where every
-- combination with ⌘ and ⌥ is taken by apps. `mac`: what a Mac has there too, for fingers that know it.
local function bind(keys, what, more) hl.bind(keys, what, more or {}) end
local mac = bind
bind("SUPER + Tab", ask("tab", 1), { repeating = true })
bind("SUPER + SHIFT + Tab", ask("tab", -1), { repeating = true })
bind("SUPER + grave", ask("nextWindow", 1))
bind("SUPER + SHIFT + grave", ask("nextWindow", -1))
-- ⌘Q ends the app in front: every window of it is asked to close. The compositor does it itself, so it works at once, and even
-- while the desktop is busy or does not know the app.
-- An app that was asked and is still there as it was does not listen: when it is asked again, Force Quit opens.
local asked = {}
local function quit(class)
    local front = hl.get_active_window()
    local app = class or front and front.class
    if not app then return end
    if app == "" then return hl.dispatch(hl.dsp.window.close({ window = front })) end -- it has not said what it is: only this window
    local windows, now = {}, os.time()
    for _, window in ipairs(hl.get_windows()) do
        if window.class == app then windows[#windows + 1] = window end
    end
    local before = asked[app]
    asked[app] = { at = now, windows = #windows }
    if before and before.windows == #windows and now - before.at >= 2 and now - before.at <= 30 then asked[app] = nil; say("forceQuit", "do") end
    for _, window in ipairs(windows) do hl.dispatch(hl.dsp.window.close({ window = window })) end
end
DYNOS_QUIT = quit
-- The Island says that Caps Lock or Num Lock changed: it hears the key being let go, and nobody has to ask all the time.
for _, key in ipairs({ "Caps_Lock", "Num_Lock" }) do
    bind(key, hl.dsp.event("dynos-lock-key"), { release = true, non_consuming = true, ignore_mods = true, locked = true })
end
-- The lid has a magnet, and the sensor under it speaks to the compositor itself: the screen is dark before the lid is down, and does not
-- wait for the sleep that follows a second later. Opened, it is on with the first thing the compositor does. In that second a finger that
-- leaves the trackpad would light it again: for three seconds of being awake it may not. Next to another screen the lid changes nothing.
local function lid(shut)
    if shut and #hl.get_monitors() > 1 then return end
    local function touch(lights) hl.config({ misc = { key_press_enables_dpms = lights, mouse_move_enables_dpms = lights } }) end
    touch(not shut)
    if shut then hl.timer(function() touch(true) end, { timeout = 3000, type = "oneshot" }) end
    hl.dispatch(hl.dsp.dpms({ action = shut and "off" or "on" }))
end
DYNOS_LID = lid
bind("switch:on:Lid Switch", function() lid(true) end, { locked = true })
bind("switch:off:Lid Switch", function() lid(false) end, { locked = true })
bind("SUPER + Q", function() quit() end)
bind("SUPER + H", ask("hide"))
bind("SUPER + ALT + H", ask("hideOthers"))
bind("SUPER + M", ask("minimize"))
bind("SUPER + ALT + D", ask("dockHides"))
bind("SUPER + CTRL + I", dynoshell("island keys")) -- ⌥⌘I belongs to the tools for developers in a browser
bind("SUPER + CTRL + SHIFT + I", dynoshell("island hide"))
bind("SUPER + ALT + equal", hl.dsp.exec_cmd("hyprctl dynos closer 1.4142"), { repeating = true }) -- two steps are twice as large
bind("SUPER + ALT + minus", hl.dsp.exec_cmd("hyprctl dynos closer 0.7071"), { repeating = true })
bind("SUPER + ALT + 8", hl.dsp.exec_cmd("hyprctl dynos closer toggle"))
bind("SUPER + ALT + Escape", ask("forceQuit"))
bind("SUPER + SHIFT + Q", ask("logOut"))
bind("SUPER + ALT + Q", ask("lock"))
mac("SUPER + CTRL + Q", ask("lock"))
bind("SUPER + CTRL + F", ask("fullScreen"))
bind("SUPER + CTRL + space", ask("emoji"))
bind("SUPER + space", ask("apps")) -- Horizon
bind("SUPER + ALT + space", hl.dsp.exec_cmd("dynos-vault"))
bind("SUPER + ALT + T", hl.dsp.exec_cmd("dynos-quantum --drop")) -- a terminal that comes and goes
bind("SUPER + SHIFT + 3", dynoshell("capture screen"))
bind("SUPER + SHIFT + 4", dynoshell("capture area"))
bind("SUPER + SHIFT + 5", dynoshell("capture bar"))
bind("SUPER + SHIFT + ALT + 3", dynoshell("capture screenCopy"))
bind("SUPER + SHIFT + ALT + 4", dynoshell("capture areaCopy"))
mac("SUPER + SHIFT + CTRL + 3", dynoshell("capture screenCopy"))
mac("SUPER + SHIFT + CTRL + 4", dynoshell("capture areaCopy"))
bind("SUPER + SHIFT + 2", dynoshell("tools text")) -- copies the text in what is dragged over
bind("SUPER + SHIFT + ALT + C", dynoshell("tools color"))
bind("SUPER + SHIFT + ALT + V", dynoshell("tools pastePlain"))
bind("SUPER + ALT + N", dynoshell("tools note"))
bind("SUPER + SHIFT + space", dynoshell("tools dictate down")) -- held: what is said is typed when it is let go; tapped: when it is quiet
bind("SUPER + SHIFT + space", dynoshell("tools dictate up"), { release = true, transparent = true }) -- transparent: also when ⌘ is let go first
bind("SUPER + SHIFT + ALT + W", dynoshell("tools rewrite"))
mac("CTRL + up", ask("mission"))
bind("CTRL + down", ask("app"))
bind("CTRL + left", hl.dsp.focus({ workspace = "r-1" }))
bind("CTRL + right", hl.dsp.focus({ workspace = "r+1" }))
for i = 1, 9 do bind("CTRL + " .. i, hl.dsp.focus({ workspace = i })) end
bind("F11", ask("desktop"))
bind("F3", ask("mission"))
bind("F4", ask("apps")) -- Horizon

-- Tiling: ⌃⌘ and an arrow for halves, with ⇧ for quarters, ⌥⌘ and a key for the rest
local places = { left = "0,0,0.5,1", right = "0.5,0,0.5,1", up = "0,0,1,0.5", down = "0,0.5,1,0.5" }
for key, place in pairs(places) do bind("SUPER + CTRL + " .. key, ask("place-" .. place)) end
local corners = { left = "0,0,0.5,0.5", up = "0.5,0,0.5,0.5", right = "0.5,0.5,0.5,0.5", down = "0,0.5,0.5,0.5" }
for key, place in pairs(corners) do bind("SUPER + CTRL + SHIFT + " .. key, ask("place-" .. place)) end
bind("SUPER + CTRL + 1", ask("place-0,0,0.333333,1")) -- thirds, and two of them
bind("SUPER + CTRL + 2", ask("place-0.333333,0,0.333333,1"))
bind("SUPER + CTRL + 3", ask("place-0.666667,0,0.333333,1"))
bind("SUPER + CTRL + 4", ask("place-0,0,0.666667,1"))
bind("SUPER + CTRL + 5", ask("place-0.333333,0,0.666667,1"))
bind("SUPER + ALT + return", ask("zoom"))
bind("SUPER + ALT + C", ask("center"))
-- The Dock never has the keyboard, so nobody tells it which keys are held: this does, and the click goes on to whoever it was for.
for keys, names in pairs({ ["ALT"] = "option", ["SUPER"] = "command", ["SUPER + ALT"] = "option command" }) do
    bind(keys .. " + mouse:272", hl.dsp.event("dynos-click " .. names), { non_consuming = true })
end
bind("SUPER + mouse:272", hl.dsp.window.drag(), { mouse = true }) -- three fingers are this button too
bind("SUPER + ALT + mouse:272", hl.dsp.window.resize(), { mouse = true })
bind("SUPER + mouse:273", hl.dsp.window.resize(), { mouse = true })

-- The trackpad ---------------------------------------------------------------------------------------------------
-- Three fingers hold and drag, so four fingers swipe; without that drag it is three. `far`: how many of the trackpad's
-- units are all the way. What follows the fingers gets every step of them, and never goes past where it began. Two fingers belong to
-- the app, three hold, four swipe, and the whole hand pinches: each number of fingers does one thing, so none is taken for another.
local chosen = DYNOS_GESTURES or {}
local fingers = chosen.drag == false and 3 or 4
local function follows(name, far, travel, least, most)
    local gone = 0
    local function way() return math.max(least or -math.huge, math.min(most or math.huge, gone / far)) end
    return {
        start = function() gone = 0; say(name, "start") end,
        update = function(e) gone = travel(e, gone); say(name, "update", way()) end,
        finish = function(e) say(name, e and e.cancelled and "cancel" or "end", way()) end,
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
local function toggles(popup) return function() hl.dispatch(dynoshell("island toggle " .. popup)) end end
local function takes(where) return function() hl.dispatch(hl.dsp.window.move({ workspace = where })) end end

local does = { fullscreen = "fullscreen", float = "float", scratchpad = "special" }
does.spotlight = ask("apps") -- Horizon, as it is called in the settings of before
for _, popup in ipairs({ "control-centre", "dashboard", "notifications" }) do does[popup] = toggles(popup) end
local function swipe(direction, what, own)
    if what == "off" then return end
    hl.gesture({ fingers = fingers, direction = direction, action = what and does[what] or own })
end

if chosen.swipe ~= "off" then hl.gesture({ fingers = fingers, direction = "horizontal", action = "workspace" }) end
local far = fingers == 4 and 480 or 640 -- 30 mm: the steps of four fingers are not accelerated (packages/libinput), those of three are
swipe("up", chosen.up, follows("vertical", far, up, 0, nil))     -- Mission Control
swipe("down", chosen.down, follows("vertical", far, up, nil, 0)) -- the windows of the app
local hand = follows("pinch", 1, function(e) return (e.scale or 1) - 1 end) -- Horizon, and the desktop
if chosen.pinch ~= "off" then hl.gesture({ fingers = 5, direction = "pinch", action = chosen.pinch and does[chosen.pinch] or hand }) end
hl.gesture({ fingers = fingers, direction = "horizontal", mods = "SUPER", action = flick(takes("r+1"), takes("r-1"), "x") })
hl.gesture({ fingers = fingers, direction = "vertical", mods = "SUPER", action = flick(toggles("control-centre"), toggles("notifications"), "y") })
hl.gesture({ fingers = 2, direction = "pinch", mods = "SUPER", action = "cursor_zoom", mode = "live" })

end
