.pragma library
.import "Newton.js" as Newton

// The shape of liquid glass, as in dynos/Optics.hpp of the compositor: a drop on a level surface (Young-Laplace).
var PANE = 15                             // how thick a wide pane is on Earth
var ANGLE = 68 * Math.PI / 180            // at which its edge meets what it lies on
var N = 32
var known = {}

// How much wider the bent edge of a pane is than usual, from its corner as the radius of a circle that is as deep (Optics.hpp).
var WIDEST = 1.8, LARGE = 32, MENU = 12
function wideOf(deep) { return 1 + (WIDEST - 1) * Math.max(0, Math.min(1, (deep - MENU) / (LARGE - MENU))) }
function capillary() { return PANE / (2 * Math.sin(ANGLE / 2)) * Math.sqrt(9.80665 / Math.max(Newton.world.gravity, 0.05)) }

// { reach, thickness, slope: [32], rise: [32] }, entry i at the depth reach·(i/31)²
function paneOf(half, wide) {
    wide = Math.round((wide || 1) * 50) / 50
    var name = wide + "/" + Math.round(half * 2) + "/" + Newton.world.gravity
    if (known[name]) return known[name]
    half = Math.round(half * 2) / 2
    var l = capillary() * wide, reach = Math.min(Math.max(half, 1), 8 * l), step = Math.min(l, reach) / 30
    function next(p, k, h) {
        var f = function (z, a) { return [Math.cos(a), Math.sin(a), k + z / (l * l)] }
        var A = f(p[1], p[2]), B = f(p[1] + A[1] * h / 2, p[2] + A[2] * h / 2), C = f(p[1] + B[1] * h / 2, p[2] + B[2] * h / 2), D = f(p[1] + C[1] * h, p[2] + C[2] * h)
        return [0, 1, 2].map(function (i) { return p[i] + (A[i] + 2 * B[i] + 2 * C[i] + D[i]) * h / 6 })
    }
    function fall(k, all) {
        var p = [0, 0, 0]
        for (;;) {
            if (all) all.push(p)
            var q = next(p, k, step)
            if (q[2] >= ANGLE) {
                var from = 0, to = step
                for (var i = 0; i < 24; ++i) { var m = (from + to) / 2; if (next(p, k, m)[2] < ANGLE) from = m; else to = m }
                q = next(p, k, to)
                if (all) all.push(q)
                return q
            }
            p = q
            if (p[0] > 2 * reach) return p
        }
    }
    var low = Math.log(1e-9 / l), high = Math.log(4 / reach + 4 / l)
    for (var n = 0; n < 30; ++n) { var mid = (low + high) / 2; if (fall(Math.exp(mid))[0] > reach) low = mid; else high = mid }
    var points = [], edge = fall(Math.exp(high), points), slope = [], rise = []
    for (var i = N - 1, j = 1; i >= 0; --i) {
        var x = edge[0] - reach * Math.pow(i / (N - 1), 2)
        while (j < points.length - 1 && points[j][0] < x) ++j
        var a = points[j - 1], b = points[j], t = Math.max(0, Math.min(1, (x - a[0]) / Math.max(1e-9, b[0] - a[0])))
        slope[i] = a[2] + (b[2] - a[2]) * t
        rise[i] = edge[1] - a[1] - (b[1] - a[1]) * t
    }
    return known[name] = { reach: reach, thickness: edge[1], slope: slope, rise: rise }
}
