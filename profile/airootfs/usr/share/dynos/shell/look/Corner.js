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
// Round ends are half circles; everything else has the corner without a break. What becomes the one out of the other
// (physics/Morph.js) bends that way little by little: ROUND of its side is as round as a small thing with free corners.
var ROUND = 2 * SHARE
function powerOf(radius, small) { return 2 + (POWER - 2) * Math.max(0, Math.min(1, (small - 1 - 2 * radius) / ((1 - ROUND) * small))) }

function capsule(height) { return height / 2 }

// 4. A window has WINDOW px, measured as designers do: its corner is as deep as a circle of that radius. Bent with POWER it
//    is `reach` times as long. A window too small for that is as round as an app icon. (packages/hyprland/dynos/Corner.hpp)
var WINDOW = 32
var ICON = 0.224
function reach(power) { return (1 - Math.SQRT1_2) / (1 - Math.pow(2, -1 / power)) }
function ofWindow(shorter) { return Math.min(WINDOW, ICON * shorter) * reach(POWER) }
// How far a corner of the length `radius` comes in from the side, `down` from the top: what is nearer gets cut off.
function inset(radius, down) { return radius * (1 - Math.pow(1 - Math.pow(Math.max(0, Math.min(1, (radius - down) / radius)), POWER), 1 / POWER)) }

// 5. The bar on top of a window and the lights in it (close, minimize, zoom) come from the corner too, by the golden ratio
//    GOLD. Because GOLD = 2/GOLD + 1/GOLD², a light with SIDE around it fills the bar exactly: it is as far from the top of
//    the window as from its side, whatever the corner. Even numbers of pixels keep every middle sharp.
//    The same numbers, for those that cannot ask here: dynos/Corner.hpp, TitleBars.js in the DynoShell patch, gtk/4.css,
//    themes/dynOS and firefox/lights.css. tests/desktop/bar_test.py compares them all.
var GOLD = (1 + Math.sqrt(5)) / 2
function golden(power) { return 2 * Math.round(WINDOW * Math.pow(GOLD, power) / 2) }
var BAR = golden(1)                       // 52: how high the bar is
var SIDE = golden(-1)                     // 20: from the edges of the window to the first light, and from the last one to what follows
var LIGHT = golden(-2)                    // 12: how wide a light is
var GAP = golden(-3)                      // 8: between two of them
var RIM = GAP                             // 8: the glass of a window beside its sheet of paper
var CONTROL = BAR - 2 * RIM                // 36: what is pressed in the bar: as far from the top of the window as from its side, so its round end has its middle where the first light has it
var LIGHTS = 3 * LIGHT + 2 * GAP          // 52: all three together are as wide as the bar is high

// 6. What lies on a sheet of paper keeps away from its edge, the same at all four sides and in every app: what has a shape of its
//    own (a card, the coloured row of a list) by a light, words by the width of the side of the bar. So a card has a GAP inside
//    before its words begin, because LIGHT + GAP = SIDE, and all words of a page stand below each other. What scrolls has it
//    before its beginning and after its end and still goes on to the edge. Pictures, films and maps may fill the sheet.
//    The same numbers: TitleBars.js in the DynoShell patch.
var PLATE = LIGHT                         // 12
var PAD = SIDE                            // 20
var STRIP = 3 * LIGHT                     // 36: a strip along an edge of the sheet: a line of small words with PLATE above and below
