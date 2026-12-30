.pragma library

// All that a window can do: one list for the menus, the keys and the palette. `run` in Room.qml does it.
var LINE = { line: true }
function to(id, label, key, more) { return Object.assign({ id: id, label: label, key: key || "" }, more || {}) }

function tabs(s) {                         // ⌘9 is the last one, however many there are
    return s.tabs.map(function (name, i) {
        var key = i < 8 ? i + 1 : i === s.tabs.length - 1 ? 9 : 0
        return to("show", name, key ? "⌘" + key : "", { value: i, checked: i === s.current })
    })
}

function menus(s) {                       // s: how things stand, see Room.qml
    var fresh = [to("tab", "Default")]
        .concat(s.profiles.length ? [{ label: "Profiles", heading: true }] : [], s.profiles.map(function (p) { return to("profile", p, "", { value: p }) }))
        .concat(s.servers.length ? [{ label: "Servers", heading: true }] : [], s.servers.map(function (n) { return to("server", n, "", { value: n }) }))
    return [
        { label: "Shell", items: [
            to("window", "New Window", "⌘N"), to("tab", "New Tab", "⌘T"), { id: "with", label: "New Tab With", items: fresh }, LINE,
            to("right", "Split Right", "⌘D"), to("down", "Split Down", "⇧⌘D"), LINE,
            to("rename", "Rename Tab…"), to("reopen", "Reopen Closed Tab", "⇧⌘T", { off: !s.closed }), LINE,
            to("close", s.panes > 1 ? "Close Pane" : "Close Tab", "⌘W"), to("closeWindow", "Close Window", "⇧⌘W")] },
        { label: "Edit", items: [
            to("copy", "Copy", "⌘C", { off: !s.selected }), to("copyColours", "Copy with Colours", "⌥⌘C", { off: !s.selected }), to("paste", "Paste", "⌘V"), to("all", "Select All", "⌘A"), LINE,
            to("find", "Find…", "⌘F"), to("next", "Find Next", "⌘G"), to("previous", "Find Previous", "⇧⌘G"), LINE,
            to("clear", "Clear", "⌘K"), to("together", "Type into All Panes", "", { checked: s.together, off: s.panes < 2 }), LINE,
            to("settings", "Settings…", "⌘,")] },
        { label: "View", items: [
            to("bigger", "Bigger", "⌘+"), to("smaller", "Smaller", "⌘−"), to("actual", "Actual Size", "⌘0"), LINE,
            to("promptUp", "Previous Prompt", "⌘↑"), to("promptDown", "Next Prompt", "⌘↓"), to("lastOutput", "Select Last Output"), LINE,
            { id: "themes", label: "Colours", items: s.themes.map(function (n) { return to("theme", n, "", { value: n, checked: n === s.theme }) }) },
            to("strip", "Status Bar", "", { checked: s.strip }), to("warmth", "Show Load as Heat", "", { checked: s.warmth }), LINE,
            to("palette", "Commands…", "⇧⌘P")] },
        { label: "Window", items: [
            to("minimize", "Minimize", "⌘M"), to("full", "Full Screen", "⌃⌘F"), LINE,
            to("zoomPane", "Zoom Pane", "⌘↩", { checked: s.zoomed, off: s.panes < 2 }), to("equal", "Equal Sizes", "", { off: s.panes < 2 }),
            to("nextPane", "Next Pane", "⌘]", { off: s.panes < 2 }), to("previousPane", "Previous Pane", "⌘[", { off: s.panes < 2 }),
            { id: "beside", label: "Select Pane", off: s.panes < 2, items: [to("left", "Left", "⌥⌘←"), to("rightOf", "Right", "⌥⌘→"), to("up", "Above", "⌥⌘↑"), to("below", "Below", "⌥⌘↓")] }, LINE,
            to("nextTab", "Next Tab", "⇧⌘]", { off: s.tabs.length < 2 }), to("previousTab", "Previous Tab", "⇧⌘[", { off: s.tabs.length < 2 })]
            .concat(s.tabs.length > 1 ? [LINE].concat(tabs(s)) : []) },
        { label: "Help", items: [to("palette2", "Commands and Keys", "⌘?")] }
    ]
}

// Without submenus, for a window that is too narrow for two sheets side by side.
function inOne(menus) {
    return menus.reduce(function (all, m) { return all.concat([{ label: m.label, heading: true }], m.items.filter(function (i) { return !i.items })) }, [])
}

function flat(menus) {                    // the ones that can be run, with the way to them
    var out = []
    function walk(items, way) {
        items.forEach(function (i) {
            if (i.items) walk(i.items, i.label)
            else if (i.id && !i.heading) out.push(Object.assign({ way: way }, i))
        })
    }
    menus.forEach(function (m) { walk(m.items, m.label) })
    return out
}

// All that has a key. It is made once: how things stand now does not matter for it.
var KEYED = flat(menus({ profiles: [], servers: [], themes: [], panes: 1, tabs: ["", "", "", "", "", "", "", "", ""] })).filter(function (a) { return a.key })

// What else runs them, for fingers that know it from elsewhere.
var ALSO = { bigger: "⌘=", nextTab: "⌃⇥", previousTab: "⌃⇧⇥" }
