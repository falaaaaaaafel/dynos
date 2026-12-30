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

// 4. A window has WINDOW px, measured as designers do: its corner is as deep as a circle of that radius. Bent with POWER it
//    is `reach` times as long. A window too small for that is as round as an app icon. (packages/hyprland/dynos/Corner.hpp)
var WINDOW = 32
var ICON = 0.224
function reach(power) { return (1 - Math.SQRT1_2) / (1 - Math.pow(2, -1 / power)) }
function ofWindow(shorter) { return Math.min(WINDOW, ICON * shorter) * reach(POWER) }
// How far a corner of the length `radius` comes in from the side, `down` from the top: what is nearer gets cut off.
function inset(radius, down) { return radius * (1 - Math.pow(1 - Math.pow(Math.max(0, Math.min(1, (radius - down) / radius)), POWER), 1 / POWER)) }
