.pragma library

// What an app may be shown of the screen: the two lists of the portal (xdg-desktop-portal-hyprland), and the answer it understands.
// Tested in tests/desktop/share_test.py.

// "4294901760[HC>]firefox[HT>]A page[HE>]94034[HA>]…": the handle, the class, the title, the address of each window
function windows(text) {
    return String(text || "").split("[HA>]").map(function (one) {
        var found = /^(\d+)\[HC>\]([\s\S]*?)\[HT>\]([\s\S]*)\[HE>\]\d*$/.exec(one)
        return found ? { answer: "window:" + found[1], app: found[2], title: found[3].replace(/\s+/g, " ").trim() } : null
    }).filter(function (one) { return one !== null })
}

// "5:eDP-1:0:0:1440:900;…": how long the name is, the name, and where the screen lies
function screens(text) {
    var out = [], rest = String(text || ""), size
    while ((size = /^(\d+):/.exec(rest))) {
        var name = rest.slice(size[0].length, size[0].length + Number(size[1]))
        var place = /^:-?\d+:-?\d+:\d+:\d+;/.exec(rest.slice(size[0].length + name.length))
        if (!place || name === "") break
        out.push({ answer: "screen:" + name, name: name })
        rest = rest.slice(size[0].length + name.length + place[0].length)
    }
    return out
}

// The screen of the Mac itself, or what the maker of another one calls it.
function nameOf(name, model) {
    if (/^(eDP|LVDS|DSI)\b/.test(name)) return "Built-in Display"
    return model && !/^(unknown|0x)/i.test(model) ? model : "Display " + name
}

// Only the pipe that share-picker made for this question.
function asked(pipe) { return /^\/[\w\/.-]+\/dynos-share\.\w+\/answer$/.test(pipe) && pipe.indexOf("..") < 0 }
