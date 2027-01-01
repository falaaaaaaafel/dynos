.pragma library
.import "Newton.js" as Newton
.import "Panes.js" as Panes

// The shape of liquid glass, as in dynos/Optics.hpp of the compositor: a drop on a level surface (Young-Laplace).
var PANE = 15                             // how thick a wide pane is on Earth
var ANGLE = 68 * Math.PI / 180            // at which its edge meets what it lies on
var N = 32

// How much wider the bent edge of a pane is than usual, from its corner as the radius of a circle that is as deep (Optics.hpp).
var WIDEST = 1.8, LARGE = 32, MENU = 12
function wideOf(deep) { return 1 + (WIDEST - 1) * Math.max(0, Math.min(1, (deep - MENU) / (LARGE - MENU))) }
function capillary() { return PANE / (2 * Math.sin(ANGLE / 2)) * Math.sqrt(9.80665 / Math.max(Newton.world.gravity, 0.05)) }

// { reach, thickness, slope: [32], rise: [32] }, entry i at the depth reach·(i/31)². Out of the table (Panes.js), between two members of the
// family: a menu asks for its glass in every picture while it opens, and letting drops fall until one is as wide took 30 ms each time.
function paneOf(half, wide) {
    var l = capillary() * (wide || 1), reach = Math.min(Math.max(half, 1), Panes.MOST * l)
    var k = Panes.MEMBERS * Math.sqrt(reach / l / Panes.MOST), at = Math.min(Panes.MEMBERS - 1, Math.floor(k))
    // The members lie at (k/64)², and between two of them it goes straight in that, not in k.
    var t = (k * k - at * at) / (2 * at + 1), a = Panes.ALL[at], b = Panes.ALL[at + 1], slope = [], rise = []
    for (var i = 0; i < N; ++i) {
        slope.push(a[i] + (b[i] - a[i]) * t)
        rise.push((a[N + i] + (b[N + i] - a[N + i]) * t) * reach)
    }
    return { reach: reach, thickness: rise[N - 1], slope: slope, rise: rise }
}
