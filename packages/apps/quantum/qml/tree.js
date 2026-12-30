.pragma library

// The panes of a tab. A tree: { pane: id }, or { row: beside each other or not, share of the first, a, b }.
function leaf(id) { return { pane: id } }

function panes(tree) { return tree.pane !== undefined ? [tree.pane] : panes(tree.a).concat(panes(tree.b)) }

// Puts `made` beside the pane `id`, or below it, at half its size each.
function split(tree, id, row, made) {
    if (tree.pane === id) return { row: row, share: 0.5, a: tree, b: leaf(made) }
    if (tree.pane !== undefined) return tree
    return { row: tree.row, share: tree.share, a: split(tree.a, id, row, made), b: split(tree.b, id, row, made) }
}

// Without the pane `id`: its neighbour gets the room. Nothing if it was the last.
function without(tree, id) {
    if (tree.pane !== undefined) return tree.pane === id ? null : tree
    var a = without(tree.a, id), b = without(tree.b, id)
    return a && b ? { row: tree.row, share: tree.share, a: a, b: b } : a || b
}

// How many panes stand beside each other (or above each other) at most: each is to get the same.
function across(tree, row) {
    if (tree.pane !== undefined) return 1
    var a = across(tree.a, row), b = across(tree.b, row)
    return tree.row === row ? a + b : Math.max(a, b)
}
function equal(tree) {
    if (tree.pane !== undefined) return tree
    var a = across(tree.a, tree.row), b = across(tree.b, tree.row)
    return { row: tree.row, share: a / (a + b), a: equal(tree.a), b: equal(tree.b) }
}

// Where all lie: { panes: { id: rect }, bars: [{ path, row, share, rect, from, length }] }. `path` finds the split again.
function layout(tree, x, y, width, height, gap, path, out) {
    out = out || { panes: {}, bars: [] }
    path = path || ""
    if (tree.pane !== undefined) {
        out.panes[tree.pane] = { x: x, y: y, width: width, height: height }
        return out
    }
    var length = (tree.row ? width : height) - gap, first = Math.round(length * tree.share), rest = length - first
    out.bars.push({ path: path, row: tree.row, share: tree.share, from: tree.row ? x : y, length: length,
        x: tree.row ? x + first : x, y: tree.row ? y : y + first, width: tree.row ? gap : width, height: tree.row ? height : gap })
    layout(tree.a, x, y, tree.row ? first : width, tree.row ? height : first, gap, path + "a", out)
    layout(tree.b, tree.row ? x + first + gap : x, tree.row ? y : y + first + gap, tree.row ? rest : width, tree.row ? height : rest, gap, path + "b", out)
    return out
}

function withShare(tree, path, share) {
    if (path === "") return { row: tree.row, share: share, a: tree.a, b: tree.b }
    var first = path.charAt(0) === "a"
    return { row: tree.row, share: tree.share, a: first ? withShare(tree.a, path.slice(1), share) : tree.a, b: first ? tree.b : withShare(tree.b, path.slice(1), share) }
}

// The pane that one sees when looking left (dx −1), right, up (dy −1) or down: the nearest, and of those the one
// that shares the most of its side.
function beside(places, id, dx, dy) {
    var me = places[id], best = null, value = -Infinity
    for (var key in places) {
        var p = places[key]
        if (p === me) continue
        var gap = dx > 0 ? p.x - me.x - me.width : dx < 0 ? me.x - p.x - p.width : dy > 0 ? p.y - me.y - me.height : me.y - p.y - p.height
        var common = dx ? Math.min(me.y + me.height, p.y + p.height) - Math.max(me.y, p.y) : Math.min(me.x + me.width, p.x + p.width) - Math.max(me.x, p.x)
        if (gap < 0 || common <= 0) continue
        if (common - gap * 1000 > value) { value = common - gap * 1000; best = key }
    }
    return best
}
