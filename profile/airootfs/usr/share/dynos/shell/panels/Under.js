.pragma library
// A right click beside an open menu closes that one and opens the menu of what lies there, as if no menu had been in the way. What has
// a menu names it `menuHere(x, y)`; this finds the uppermost one below a point, the way the pointer would.
function open(item, x, y) {
    if (!item.visible || !item.enabled) return false
    const inside = item.contains(Qt.point(x, y))
    if (item.clip && !inside) return false
    const above = Array.from(item.children).map((it, i) => ({ it: it, i: i })).sort((a, b) => b.it.z - a.it.z || b.i - a.i)
    for (const kid of above) {
        const p = item.mapToItem(kid.it, x, y)
        if (open(kid.it, p.x, p.y)) return true
    }
    if (!inside || typeof item.menuHere !== "function") return false
    item.menuHere(x, y)
    return true
}
