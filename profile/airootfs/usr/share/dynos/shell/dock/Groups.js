.pragma library

// Several apps in one place of the Dock: [{ id, apps: [ids] }]. Where a group stands says the list of what is pinned, in which its id
// lies among those of the apps. An idea of Tepi (MIT, R. Revaldo Vabiansyah). Both lists come out of a file and are read as such.

const MARK = "group:"
const SHOWN = 4                           // small pictures on its icon
const MOST = 24

function is(id) { return String(id).startsWith(MARK) }
function clean(list) {
    const seen = {}, out = []
    for (const one of list && typeof list === "object" && list.length > 0 ? Array.from(list) : []) {
        if (!one || !is(one.id) || seen[one.id] || !one.apps || !(one.apps.length > 0)) continue
        const apps = Array.from(one.apps).filter(a => typeof a === "string" && a && !is(a) && !seen[a] && (seen[a] = true)).slice(0, MOST)
        if (!apps.length) continue
        seen[one.id] = true
        out.push({ id: one.id, apps: apps })
    }
    return out
}
function find(list, id) { return clean(list).find(g => g.id === id) || null }
function of(list, app) { return clean(list).find(g => g.apps.includes(app)) || null } // the one it is in
function members(list, id) { const group = is(id) ? find(list, id) : null; return group ? group.apps : [id] }

// All of these give both lists as they are afterwards: { groups, pinned }.
function make(list, pinned, one, other, now) {
    const groups = clean(list), id = MARK + now.toString(36)
    if (one === other) return { groups: groups, pinned: pinned }
    const at = pinned.indexOf(one), rest = pinned.filter(p => p !== one && p !== other)
    rest.splice(at < 0 ? rest.length : pinned.slice(0, at).filter(p => p !== other).length, 0, id)
    return { groups: groups.concat([{ id: id, apps: [one, other] }]), pinned: rest }
}
function put(list, pinned, id, app) { return { groups: clean(list).map(g => g.id === id && !g.apps.includes(app) ? { id: id, apps: g.apps.concat([app]) } : g), pinned: pinned.filter(p => p !== app) } }
// It stands beside the group then. One app alone is no group: it takes its place.
function take(list, pinned, id, app) {
    const group = find(list, id)
    if (!group || !group.apps.includes(app)) return { groups: clean(list), pinned: pinned }
    const left = group.apps.filter(a => a !== app), out = []
    for (const p of pinned) if (p !== app) { if (p !== id) out.push(p); else out.push(...(left.length > 1 ? [id] : left), app) }
    return { groups: left.length > 1 ? clean(list).map(g => g.id === id ? { id: id, apps: left } : g) : clean(list).filter(g => g.id !== id), pinned: out }
}
function open(list, pinned, id) {
    const group = find(list, id), out = []
    for (const p of pinned) { if (p !== id) out.push(p); else if (group) out.push(...group.apps.filter(a => !pinned.includes(a))) }
    return { groups: clean(list).filter(g => g.id !== id), pinned: out }
}
// What it is called: nobody has to think of a name.
function nameOf(names) { return names.length < 3 ? names.join(" and ") : names.slice(0, 2).join(", ") + " and " + (names.length - 2) + " more" }
