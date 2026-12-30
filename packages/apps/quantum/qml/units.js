.pragma library
.import "../sigma/Sum.js" as Sum

// What a number with a unit is in the other units of its kind: [{ text, unit }]. Nothing if it is none.
var MOST = 1e15
function read(text) {
    var parts = /^\s*([-+−]?\d[\d  ,_]*(?:\.\d+)?(?:[eE][-+]?\d+)?)\s*([^\s\d].*?)\s*$/.exec(text.slice(0, 60))
    if (!parts) return null
    var value = Number(parts[1].replace(/[  ,_]/g, "").replace("−", "-")), unit = Sum.unitOf(parts[2])
    return unit && isFinite(value) ? { value: value, unit: unit } : null
}
function others(text) {
    var it = read(text), out = []
    if (!it) return out
    for (var name in Sum.UNITS[it.unit.kind]) {
        if (name === it.unit.name) continue
        var value = Sum.convert(it.value, it.unit.name, name)
        if (value === 0 || Math.abs(value) > 1e-6 && Math.abs(value) < MOST)
            out.push({ unit: name, text: Sum.show(Number(value.toPrecision(6)), false) + " " + name, far: Math.abs(Math.log(Math.abs(value) || 1) / Math.LN10 - 1) })
    }
    // The first is the one that reads best: a number of one to three digits.
    return out.sort(function (a, b) { return a.far - b.far })
}
