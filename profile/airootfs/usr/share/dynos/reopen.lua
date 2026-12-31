-- Windows that come back after a restart appear where they were (shell/desktop/Reopen.qml). Each app has a row of places, and
-- its next window takes the first of them: as a rule, so the compositor never shows it anywhere else. One rule at a time for
-- each app, or its second window would take the place of the first.
--   DYNOS_REOPEN.expect(class, places)     instead of what is still left of this row
--   DYNOS_REOPEN.finish()                  the rules go; after SECONDS they go by themselves
-- A place: { class, x, y, w, h, desk, z, screen, front, full, away, pin, tiled }, as Reopen.js has them.
if DYNOS_REOPEN then return end
local SECONDS, ABOVE = 120, 1000000
local CHOSEN = (1 << 1) | (1 << 4)       -- eFocusReason: a key, a click. The app that was in front no longer comes first then
local rows, rules, open, ears = {}, {}, {}, {}
local count, free = 0, true

local function plain(class) return "^(" .. class:gsub("[^%w_\128-\255]", "\\%0") .. ")$" end

local function wait(class)
    if rules[class] then rules[class]:set_enabled(false); rules[class] = nil end
    local place = rows[class] and rows[class][1]
    if not place then return end
    count = count + 1
    local first = place.front and free or false
    rules[class] = hl.window_rule({
        name = "dynos-reopen-" .. count,
        match = { class = plain(class) },
        float = not place.tiled,
        move = { place.x, place.y },
        size = { place.w, place.h },
        monitor = place.screen and (first and place.screen or place.screen .. " silent") or nil,
        workspace = first and place.desk or place.desk .. " silent",
        no_initial_focus = not first and not place.full, -- Hyprland fills the screen only with a window that may have the keyboard
        fullscreen = place.full,
        pin = place.pin,
    })
end

local function there(one) return one.address and hl.get_window("address:" .. one.address) end
local function lift(one) hl.dispatch(hl.dsp.window.alter_zorder({ mode = "top", window = "address:" .. one.address })) end

ears[#ears + 1] = hl.on("window.open_early", function(w)
    local row = rows[w.class]
    if row and row[1] then
        local place = table.remove(row, 1)
        if place.front then
            for _, one in ipairs(open) do one.front = false end
        end
        open[#open + 1] = { address = w.address, z = place.z, front = place.front, away = place.away }
        wait(w.class)
    elseif w.class ~= "" then              -- one that somebody opens meanwhile lies above
        count = count + 1
        open[#open + 1] = { address = w.address, z = ABOVE + count, new = true }
    end
end)

ears[#ears + 1] = hl.on("window.open", function(w)
    local mine, front
    for i = #open, 1, -1 do
        if not there(open[i]) then table.remove(open, i) end
    end
    for _, one in ipairs(open) do
        if one.address == w.address then mine = one end
        if one.front then front = one end
    end
    if not mine then return end
    if mine.new and w.active then free = false end
    if mine.away then return end
    table.sort(open, function(a, b) return a.z < b.z end)
    for _, one in ipairs(open) do
        if one.z > mine.z and not one.away then lift(one) end
    end
    if front and free and mine ~= front and w.active then hl.dispatch(hl.dsp.focus({ window = "address:" .. front.address })) end
end)

ears[#ears + 1] = hl.on("window.active", function(w, reason)
    if w and reason & CHOSEN ~= 0 then free = false end
end)

-- An app that comes back does not call for the keyboard, and does not climb out of the Dock.
local quiet = hl.window_rule({ name = "dynos-reopen-quiet", match = { class = ".+" }, focus_on_activate = false })
quiet:set_enabled(true)

DYNOS_REOPEN = {
    expect = function(class, places)
        rows[class] = places
        wait(class)
    end,
    finish = function()
        if not DYNOS_REOPEN then return end
        DYNOS_REOPEN = nil
        for _, ear in ipairs(ears) do ear:remove() end
        for _, rule in pairs(rules) do rule:set_enabled(false) end
        quiet:set_enabled(false)
    end,
}
local mine = DYNOS_REOPEN
hl.timer(function() if DYNOS_REOPEN == mine then mine.finish() end end, { timeout = SECONDS * 1000, type = "oneshot" })
