-- A compositor that only writes down what it is told, and complains where Hyprland would (for compositor_test.py).
-- usage: lua compositor.lua FOLDER     with DynoShell's hyprland.lua and the files it loads
local said = {}
local function note(...) said[#said + 1] = table.concat({ ... }, "\t") end
local function flat(prefix, value)
    if type(value) ~= "table" or #value > 0 then return note("set", prefix, tostring(type(value) == "table" and #value or value)) end
    local keys = {}
    for key in pairs(value) do keys[#keys + 1] = key end
    table.sort(keys)
    for _, key in ipairs(keys) do flat(prefix == "" and key or prefix .. "." .. key, value[key]) end
end
local function named(name)
    return setmetatable({}, { __index = function(_, key) return named(name .. "." .. key) end, __call = function(_, first)
        if type(first) == "table" then
            local words = {}
            for key, value in pairs(first) do words[#words + 1] = key .. "=" .. tostring(value) end
            table.sort(words); first = table.concat(words, ",")
        end
        return setmetatable({ says = name .. "(" .. tostring(first or "") .. ")" }, { __tostring = function(it) return it.says end })
    end })
end
local axis = { up = "vertical", down = "vertical", left = "horizontal", right = "horizontal", pinchin = "pinch", pinchout = "pinch" }
local gestures = {}
hl = {
    dsp = named("dsp"),
    config = function(values) flat("", values) end,
    bind = function(keys, what, more)
        assert(keys and what, "a bind without keys or action"); note("bind", keys, type(what) == "table" and what.says or "function", more and more.non_consuming and "goes on" or nil)
        return { set_enabled = function(_, on) note(on and "on" or "off", keys, type(what) == "table" and what.says or "function") end }
    end,
    gesture = function(g)
        assert(type(g.fingers) == "number" and g.fingers >= 2 and g.direction and g.action, "a gesture that says too little")
        for _, had in ipairs(gestures) do
            if had.fingers == g.fingers and had.mods == g.mods and (had.direction == g.direction or had.direction == axis[g.direction]) then error("Gesture will be overshadowed by a previous gesture") end
        end
        gestures[#gestures + 1] = g
        if type(g.action) == "table" then assert(g.action.start or g.action.update or g.action.finish, "an action that does nothing") end
        note("gesture", g.fingers .. " " .. g.direction .. (g.mods and " " .. g.mods or ""), type(g.action))
    end,
    dispatch = function(what) note("dispatch", tostring(what.says)) end,
    on = function() end, exec_cmd = function() end,
}
for _, name in ipairs({ "curve", "animation", "window_rule", "layer_rule", "workspace_rule", "monitor", "env", "device", "define_submap" }) do hl[name] = function(first) note(name, type(first) == "table" and tostring(first.name or first.leaf or "") or tostring(first)) end end

DYNOSHELL_CONFIG = arg[1]
local fine, problem = pcall(dofile, arg[1] .. "/hyprland.lua")
if not fine then note("problem", (tostring(problem):gsub("%s+", " "))) end
-- What four fingers do that go up and then further down than they came from
for _, g in ipairs(gestures) do
    if type(g.action) == "table" and g.direction ~= "pinch" then
        for _, dy in ipairs({ -160, 400 }) do g.action.start(); g.action.update({ delta = { x = dy, y = dy } }); g.action.finish({ cancelled = false }) end
        note("then"); g.action.start(); g.action.update({ delta = { x = 0, y = 0 } }); g.action.finish({ cancelled = true })
    end
end
print(table.concat(said, "\n"))
