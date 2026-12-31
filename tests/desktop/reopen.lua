-- A compositor that only knows what profile/airootfs/usr/share/dynos/reopen.lua asks of it: rules are read when a window comes, then
-- `window.open_early` is told, it gets the keyboard or not, and `window.open` is told. Usage: lua reopen.lua FILE SCRIPT
-- SCRIPT may use `hl`, `come(class)` -> window, `line()` -> the classes and numbers of all windows from the back to the front.
local heard, rules, timers = {}, {}, {}
local windows, number = {}, 0
active, said = nil, {}

local function handle(t) return setmetatable({}, { __index = t }) end
hl = {
    dsp = { focus = function(a) return { "focus", a.window } end, window = { alter_zorder = function(a) return { a.mode, a.window } end } },
    on = function(name, act)
        heard[name] = heard[name] or {}
        local ear = { act = act }
        table.insert(heard[name], ear)
        return { remove = function() ear.act = nil end }
    end,
    window_rule = function(rule)
        assert(rule.name and rule.match, "a rule without a name")
        local one = { rule = rule, on = true }
        table.insert(rules, one)
        return { set_enabled = function(_, on) one.on = on end }
    end,
    timer = function(act, about) table.insert(timers, { act = act, about = about }) end,
    get_window = function(which)
        for _, w in ipairs(windows) do if "address:" .. w.address == which then return w end end
    end,
}
local function tell(name, ...) for _, ear in ipairs({ table.unpack(heard[name] or {}) }) do if ear.act then ear.act(...) end end end
local function top(w) for i, other in ipairs(windows) do if other == w then table.insert(windows, table.remove(windows, i)) break end end end
function focus(w, reason)
    if active then active.active = false end
    active = w; w.active = true
    tell("window.active", w, reason or 0)
end
function hl.dispatch(what)
    local w = hl.get_window(what[2])
    if not w then return end
    if what[1] == "top" then top(w) else assert(what[1] == "focus"); focus(w, 0) end
end
function matching(class)
    local all = {}
    for _, one in ipairs(rules) do
        local pattern = one.rule.match.class:gsub("\\", "%%"):gsub("^%^%(", "^"):gsub("%)%$$", "$"):gsub("%.%+", ".+")
        if one.on and class:match(pattern) then table.insert(all, one.rule) end
    end
    return all
end
function come(class)
    number = number + 1
    local w = { class = class, address = string.format("0x%x", number), number = number }
    for _, rule in ipairs(matching(class)) do for key, value in pairs(rule) do if key ~= "match" and key ~= "name" then w[key] = value end end end
    table.insert(windows, w)
    tell("window.open_early", w)
    local silent = tostring(w.workspace):match(" silent$") or tostring(w.monitor):match(" silent$")
    if not w.no_initial_focus and not silent then focus(w) end
    tell("window.open", w)
    return w
end
function go(w) for i, other in ipairs(windows) do if other == w then table.remove(windows, i) break end end if active == w then active = nil end end
function line() local all = {} for _, w in ipairs(windows) do table.insert(all, w.class .. w.number) end return table.concat(all, " ") end
function later() for _, t in ipairs(timers) do t.act() end end
function rest() local n = 0 for _, one in ipairs(rules) do if one.on then n = n + 1 end end return n end
function ok(what, good, seen) print((good and "OK    " or "FAILED") .. " " .. what .. (good and "" or "   " .. tostring(seen))) end

dofile(arg[1])
dofile(arg[2])
