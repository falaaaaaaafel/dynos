.pragma library

// Menus that apps hand over, read from what `busctl --json=short` says. Three languages: com.canonical.dbusmenu (Firefox, Qt),
// org.gtk.Menus (LibreOffice, apps made with GTK) and org.dynos.Menus (our apps). All become the items of MenuSheet: { label, key, checked, off, line,
// items | load, act }; `act` is what desktop/AppMenus.qml sends when it is chosen.

function plain(value) {                   // { type, data } wraps every variant
    if (Array.isArray(value)) return value.map(plain)
    if (value && typeof value === "object") {
        if (value.type !== undefined && value.data !== undefined) return plain(value.data)
        const out = {}
        for (const key in value) out[key] = plain(value[key])
        return out
    }
    return value
}
function answer(text) {
    try { return plain(JSON.parse(text).data) } catch (e) { return null }
}

// "_File" underlines the F elsewhere; "__" is a real one.
function label(text) { return String(text || "").replace(/_(_?)/g, "$1").replace(/\.\.\.$/, "…").trim() }

const SIGNS = { return: "↩", kp_enter: "⌤", enter: "⌤", escape: "⎋", tab: "⇥", backspace: "⌫", delete: "⌦", left: "←", right: "→", up: "↑", down: "↓", page_up: "⇞", prior: "⇞", page_down: "⇟", next: "⇟", home: "↖", end: "↘",
    space: "Space", plus: "+", equal: "=", minus: "−", comma: ",", period: ".", slash: "/", backslash: "\\", bracketleft: "[", bracketright: "]", semicolon: ";", apostrophe: "'", grave: "`" }
const MODIFIERS = { control: "⌘", primary: "⌘", ctrl: "⌘", super: "⌃", meta: "⌃", alt: "⌥", shift: "⇧" }
// The app hears Control where the person presses Command (keys.conf), except where the desktop keeps ⌘ and that key for itself:
// keys/taken.json in one line, by what is held besides (S Shift, A Alt). tests/keys_test.py compares them.
const TAKEN = { "": { "⌃": "tab space grave h m period", "⌥": "left right up down backspace delete" }, S: { "⌃": "tab grave space q 2 3 4 5", "⌥": "left right up down" }, A: { "⌃": "h d c n q t escape space return equal minus 8" }, AS: { "⌃": "3 4 c v w" } }
function control(low) {
    const held = (low.includes("alt") ? "A" : "") + (low.includes("shift") ? "S" : ""), key = low.find(w => !MODIFIERS[w])
    return Object.keys(TAKEN[held] || {}).find(sign => TAKEN[held][sign].split(" ").includes(key)) || "⌘"
}
// A Mac app hears Command itself, which it calls Super here, and Control is its own.
function keys(words, mac) {
    const mods = [], rest = [], all = words.map(w => String(w).toLowerCase())
    for (const word of words) { const low = String(word).toLowerCase(), sign = MODIFIERS[low]; if (sign) mods.push(mac && low === "super" ? "⌘" : mac && low === "control" ? "⌃" : sign === "⌘" ? control(all) : sign); else rest.push(SIGNS[low] || (word.length === 1 ? word.toUpperCase() : word)) }
    return ["⌃", "⌥", "⇧", "⌘"].filter(m => mods.includes(m)).join("") + rest.join("")
}
function accel(text) {                    // "<Primary><Shift>s"
    return text ? keys((text.match(/<[^>]+>|[^<>]+/g) || []).map(w => w.replace(/[<>]/g, ""))) : ""
}

function tidy(items) {                    // no line at an end, and never two together
    const out = []
    for (const item of items) if (!item.line || out.length && !out[out.length - 1].line) out.push(item)
    while (out.length && out[out.length - 1].line) out.pop()
    return out
}

// ---- org.dynos.Menus: a list in JSON, in the words of MenuSheet already ----
function own(text) {
    const live = i => Object.assign({}, i, { label: i.label || i.title }, i.items ? { menu: 0, items: i.items.map(live) } : i.id && !i.heading ? { act: { id: i.id, value: i.value } } : {})
    try { return JSON.parse(text).map(live) } catch (e) { return [] }
}

// ---- com.canonical.dbusmenu: GetLayout gives [revision, [id, properties, children]] ----
function dbus(node, mac) {
    const items = []
    for (const [id, p, children] of node ? node[2] : []) {
        if (p.visible === false) continue
        if (p.type === "separator") { items.push({ line: true }); continue }
        const item = { label: label(p.label), key: (p.shortcut || []).map(k => keys(k, mac))[0] || undefined, off: p.enabled === false || undefined, id: id }
        if (p["toggle-type"]) item.checked = p["toggle-state"] === 1
        if (p["children-display"] === "submenu" || children.length) { item.menu = id; if (children.length) item.items = dbus([id, p, children], mac) }
        else item.act = { id: id }
        if (item.label) items.push(item)
    }
    return tidy(items)
}

// ---- org.gtk.Menus: Start gives [[group, menu, [attributes…]]…]; sections and submenus point to another [group, menu] ----
function gtkMissing(menus) {              // groups that something points to and that are not there yet
    const have = new Set(menus.map(m => m[0])), need = new Set()
    for (const m of menus) for (const item of m[2]) for (const link of [":section", ":submenu"]) if (item[link] && !have.has(item[link][0])) need.add(item[link][0])
    return [...need]
}
// `states`: { "win.name": [enabled, type of its value, [state]] }, those of the app as "app.name"
function gtk(menus, states, at) {
    const items = []
    const here = menus.find(m => m[0] === at[0] && m[1] === at[1])
    for (const p of here ? here[2] : []) {
        if (p[":section"]) {
            const part = gtk(menus, states, p[":section"])
            if (part.length) items.push({ line: true }, ...part, { line: true })
            continue
        }
        const name = String(p.action || ""), state = states[name]
        const item = { label: label(p.label), key: accel(p.accel) || undefined }
        if (p[":submenu"]) { item.menu = p[":submenu"]; item.items = gtk(menus, states, p[":submenu"]); item.opens = p["submenu-action"] || undefined }
        else {
            if (state && state[0] === false || !name) item.off = true
            if (state && state[2] && state[2].length) item.checked = p.target !== undefined ? state[2][0] === p.target : state[2][0] === true || undefined
            item.act = { name: name, target: p.target }
        }
        if (item.label) items.push(item)
    }
    return tidy(items)
}
