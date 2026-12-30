.pragma library
.import "../physics/Newton.js" as Newton
.import "../physics/Optics.js" as Optics

// Every rounded corner of dynOS.
//
// 1. How large. A corner grows with its thing, but not without end: past two capillary lengths a drop's edge no longer
//    feels how large the drop is. So 1/r = 1/(SHARE·s) + 1/(2·l), s being the shorter side. SHARE makes an app icon of
//    56 px what it is on a Mac (22.4 % of its side). Under weaker gravity everything is a little rounder.
// 2. How it bends. A round corner jumps from straight to bent. The curve that changes its bend the least on its way
//    (least integral of (dk/ds)², tests/desktop/corner_test.py) among those |x|^n + |y|^n = 1 has n = 3.022.
// 3. One inside another shares its centre: the inner radius is the outer one less the gap. A box that hugs what is in
//    it goes the other way.
var SHARE = 0.419
var POWER = 3.022
var SMOOTHNESS = 0.6                      // the same for SmoothRectangle: 2 + 2.5·s^1.75 = POWER

function free(shorter) {
    var most = 2 * Optics.capillary()
    return 1 / (1 / (SHARE * Math.max(shorter, 1)) + 1 / most)
}
function inside(outer, gap) { return Math.max(0, outer - gap) }
function around(inner, gap) { return inner + gap }
// Round ends are half circles; everything else has the corner without a break.
function powerOf(radius, small) { return 2 * radius > small - 1 ? 2 : POWER }

function capsule(height) { return height / 2 }
