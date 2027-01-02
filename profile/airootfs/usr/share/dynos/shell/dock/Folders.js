.pragma library

// The folders that somebody has put into the Dock: [{ path, view, sort }], in their order. The list comes out of a file, so whatever is no
// folder in it is left out. Folders in the Dock with a view each go by Tepi (MIT, R. Revaldo Vabiansyah).

const MARK = "folder:"
const MOST = 12
const VIEWS = ["auto", "fan", "grid", "list"], SORTS = ["added", "name", "kind"]

function trim(path) { return String(path).replace(/(.)\/+$/, "$1") }
function clean(list) {
    const seen = {}, out = []
    for (const one of list && typeof list === "object" && list.length > 0 ? Array.from(list) : []) {
        const path = one && typeof one.path === "string" ? trim(one.path) : ""
        if (path[0] !== "/" || seen[path] || out.length >= MOST) continue
        seen[path] = true
        out.push({ path: path, view: VIEWS.includes(one.view) ? one.view : "auto", sort: SORTS.includes(one.sort) ? one.sort : "name" })
    }
    return out
}
function idOf(path) { return MARK + path }
function pathOf(id) { return String(id).startsWith(MARK) ? String(id).slice(MARK.length) : "" }
function nameOf(path, home) { return path === home ? "Home" : path === "/" ? "Computer" : path.slice(path.lastIndexOf("/") + 1) }
function find(list, id) { return clean(list).find(f => idOf(f.path) === id) || null }
function add(list, path) { return clean(clean(list).concat([{ path: path }])) }
function remove(list, id) { return clean(list).filter(f => idOf(f.path) !== id) }
function change(list, id, key, value) { return clean(clean(list).map(f => idOf(f.path) === id ? Object.assign({}, f, { [key]: value }) : f)) }
// As they stand in the Dock now. One that the Dock does not show (yet) keeps to the end, and is not lost.
function order(list, ids) {
    const at = f => { const i = ids.indexOf(idOf(f.path)); return i < 0 ? ids.length : i }
    return clean(list).map((f, i) => [f, i]).sort((a, b) => at(a[0]) - at(b[0]) || a[1] - b[1]).map(p => p[0])
}
function usual(home) { return [["Documents", "/Documents"], ["Pictures", "/Pictures"], ["Movies", "/Videos"], ["Music", "/Music"], ["Desktop", "/Desktop"], ["Home", ""]].map(e => ({ name: e[0], path: home + e[1] })) }
