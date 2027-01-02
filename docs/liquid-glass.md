# Liquid glass

How dynOS draws glass, and what was learned from hyprglass.

## Ours

One pane is a drop lying on a level surface. Its shape follows from surface tension and gravity (`dynos/Optics.hpp`,
`physics/Optics.js`), it takes colour by how thick it is (Beer and Lambert), its edge bends what is behind it into a hook, and
mirrors by Fresnel's formulas with the real index of crown glass (`dynos/liquidglass.glsl`). There are two places that draw it:

| Where | Who draws it | Files |
|---|---|---|
| Panels, menus, the Dock, windows, the Island and its pills | the compositor, in place of Hyprland's "acrylic" blur | `packages/hyprland/dynos/Glass.*`, `Panes.*`, `glass*.frag` |
| The same where a finished pane cannot be kept: turned windows, screens with other colours | the compositor, all of it for each frame | `acrylicfinish.frag` |
| Menus and controls over the page of a window | the app, over a picture of its own content | `look/LiquidGlass.qml`, `look/GlassGround.qml` |

There is no plug-in: the code is part of our compositor and of our apps.

There is one setting for all of it, in `~/.config/dynos/desktop.json`, on Constants > Appearance: `clearness`
(there it is the slider Tint, the other way round: 0 is milk or smoke, 1, as it comes, no more colour than text needs, 2 none at all, and then text
may be hard to read over some pictures: `look/Tint.js`), `blur` (0 is none, 1 a Gaussian of
8 pixels; it comes as 0.25), `blurCards` (how frosted the glass is below a card that lies on it; it comes as 1), `bend` (how strongly the edge bends what is behind it, 0 to 1; it comes as 1) and `solid` (no glass at all). The desktop shell hands it
to the compositor (`hyprctl dynos glass default dark 0.5 7 1 1 0.25 1`) and, in `~/.local/state/dynos/look.json`, to our apps, whose menus,
dialogs and buttons draw their own (`common/Desk.cpp`, `look/GlassGround.qml`). The Island has no glass of its own, it only says where its
surfaces are.

A panel says so with its blur region (`ext-background-effect`). One box is one pane, and how many pixels its top row is shorter at each
end is how round its corners are. Boxes that do not touch are panes of their own: the Island and the pills beside it are one surface.

## How it looks

It is clear and not milky, and one glass from edge to edge: as soft and as readable everywhere. There is no border between a sharp rim and a
soft middle; there was one, and it looked like a frame around a picture. What is behind is bent near the edge, as by a lens. How wide that
edge is comes from the corner (`wideOf`): a little in a button or a menu, 1.8 times as much in a window or a panel as round as one. What
shows its curve is the light on it: brighter where the edge turns to the lamp, darker where it turns away, by a power of the slope, so that
it fades inwards without an end, and none of it is left where words begin.

The bend itself is a law of its own and not the path of a ray through the drop (`glassBend`). At the rim of a window the light comes from 72
pixels further in, and the less the deeper one looks, with the third power of what is left of the 46 pixels that bend. So what is seen runs
outwards first, turns in a wide arc 26 pixels from the rim, and runs in again: a straight line behind the glass comes back 40 pixels and
ends in a round hook. The path of a ray makes such a hook too, but half as large, and a pane that is high above everything shows the same
place for 8 pixels, which is a smear. In a small pane the bend reaches to the middle, so the Dock bends as a window does in proportion to
its height: icons of twice the size make it bend twice as far, up to what a window has. Where a corner is tighter than that edge is wide,
each of its two edges bends on its own and fades where the other begins, or the direction would jump on the diagonal and break every line.
`bend` is how much of all this there is: 0 is a level pane, 1, as it comes, the whole. Light is never moved further than `GLASS_MOVES`: that
is as far as a pane looks around itself when something changes.

The colour of the glass reaches its rim: dark glass is as dark there as in its middle, and what is bent is seen through it. For a while the edge
gave way, so that the hook was seen better, and every dark pane over a light wallpaper had a clear frame. Of what is clear only the line of
light is left. What is pressed together at the rim is looked at five times for each pixel, and red a little further out than blue, as a prism
does it. That and the light on the slope grow with the third power of `bend` (`glassStrong`), so in the middle of the slider the glass is a
calm one.

A fine line of light runs along the rim, brightest towards the lamp at the upper left and, weaker, across from it. The glass takes just as
much of its own light or dark colour as the text on it needs (WCAG contrast, 7 unless a panel says something else), each pixel by itself:
a rule that looks for the brightest light around here puts a dark cloud around it. The curve of that rule is nearly straight for the eye, or
what is bright behind the glass would be a flat disc with an edge and not a soft spot. And it gives colours back that the blur took
(`glassTone`, `glassLit`).

## Why it costs so little

A pane keeps its finished picture (`Panes.cpp`), and only what has changed behind it is worked out again:

1. *gather*: what is behind, put together as small as its blur hides: to a quarter of the width and height with the blur it comes with, to
   a half with hardly any (each pixel is turned into light for itself then, so that thin lines keep their weight), and not at all without.
2. *blur*: a Gaussian in two directions at that size, 9 looks for 17 pixels at most.
3. *level*: the middle of the pane, where its surface is level and bends nothing, at half the width and height; pixel for pixel with little
   blur or none.
4. *edge*: the rim pixel for pixel, with all of the optics.
5. Onto the screen: one look per pixel.

Below a card the glass is frosted (`blurCards`), so words on it are not read together with what is behind, and what moves there does not move in the
card. No app has to say where its cards are: the compositor lays a plate of one grey with a fine grain, which covers 86 % of the glass (`FROST`), wherever
the surface itself has something that lets light through (`paintCards`; from an alpha of 0.015 on, all of it from 0.055). A card, a button and a chosen
row are found that way in every app. Panes less than 80 pixels high hold no cards and get no plate, nor does the Dock.

The other 14 % is a soft picture of what is behind, and it costs next to nothing: one pixel for a square of 8 × 8 (`SOFT`), so a sixty-fourth of the
work of a blur at full size, and only where the glass has no blur of its own. In a window that moves the cards take 146 to 161 million cycles of the
graphics card a second, no cards at all 129 to 142, and a second, blurred pane below them, as it was once, 148 to 167 instead of 98 to 108. Its squares lie still
on the screen, so nothing shimmers when a window moves, and a picture that is kept is the same, to the pixel, as one that is drawn anew.

The compositor remembers with each damage whose doing it is (`CCause`). A panel that only changes what is written on it leaves its glass as
it is, and then only step 5 is done. A pane that changes its size on every frame gets pictures with room to grow, so no memory is asked for
on the way. The old way cleared and replaced three pictures as large as the screen in each frame.

For one pane of 1400 × 1040 pixels on an Intel Iris Plus 645, in milliseconds at its highest clock
(`packages/hyprland/tests/glass_shader_test.py` runs the same shaders):

| | in the old way | now | now, with nothing new behind it |
|---|---|---|---|
| in each frame | 8.0 | 1.15 | 0.18 |

## Pictures of a window

Mission Control, Show Desktop and the Dock move or show pictures of windows. Who asks for the picture of a window gets what its app has
drawn, and that has no glass, no bar and no shadow. Put in the place of the window it was a flat dark box, and at the end, when each picture
faded by itself, what lay below was seen through it. So the shell of dynOS gets a *portrait* (`dynos/Overview.cpp`): the window as it is on
the desktop, with its kept pane of glass, its bar, its corners and its shadow, 48 pixels of air around it, and each of its pixels is one of
the screen. A window that others cover is asked for its whole pane in the frame before. Where there never was glass, because the window is
on another desktop, it shows the wallpaper. Everybody else who films a window gets what they always got.

While the overview is there (the panel `dynos-mission`) the compositor leaves the windows out and draws the panel where they would be, below
the Dock and the bar. There is no moment with both and none with neither: the first picture of the panel is the last one of the desktop.
When the panel goes, its last picture is kept as one and dissolves over the windows in 0.16 s. In a film of both ways (each picture against
the one before, in levels of 255) the first picture of the overview was 19.3 away from the desktop and is 1.3 now, and that is the files on
the desktop that begin to fade; on the way back the distance to the desktop rose again twice, and now it only falls.

## A window

A window of our apps is one pane of glass from edge to edge, so its bright, bent edge goes all the way round it. The sidebar and the
bar are that glass and nothing else. The page is a sheet of paper in it: 8 pixels of glass (`RIM`) stay free beside and below it, and the
round corners of the sheet share their centre with those of the window (`kit/AppFrame.qml`). Glass that ended where the page begins looked
broken there. On the sheet a card stays 12 pixels from the edge and words 20 (`look/Corner.js`, 6), in the dialogs too. Apps of others are
left as they are.

Three things keep that light. The app says where the paper is, and no glass is made behind it (`common/Solid.cpp`). The corners of the
page are cut by four small squares that take away what was drawn below them, where Qt would need a picture of the whole page
(`common/Cut.cpp`). And what lies on the glass, as the buttons in the bar, is no glass again but a breath of light (`Look.inlay`), so
nothing is blurred inside the app.

## A menu of an app

Menus, lists and hints of all apps fade in on the last part of their way out of the pointer and go back so, as those of the desktop do
(`physics/Morph.js`). `Morph.hpp` is the same law, `Morphing.cpp` decides for each frame what is seen of the app's menu, and the pane
below it has exactly that shape in the same frame.

## What hyprglass does

[hyprglass](https://github.com/hyprnux/hyprglass) (BSD-3-Clause, read at b4a302e) is a plug-in for Hyprland.

1. It copies what is behind a window or panel, with 60 pixels more on each side, into a picture of its own.
2. It blurs that picture with a Gaussian in two directions, at half size when the blur is strong enough to hide it. Several
   weak passes are folded into fewer strong ones (n passes of radius r equal one of r times the root of n).
3. One shader draws the glass: it moves the place it reads from near the edge, differently for red, green and blue, then
   applies dimming, contrast, tint, grain, a lit line on the edge and an inner shadow.
4. The picture is kept until something behind it changes, so a still desktop costs nothing.

A second project of the same name, [Valtterios/hyprglass](https://github.com/Valtterios/hyprglass) (MIT, read at 5279037),
lets the shell tell where its panes are and draws several panes of a panel in one go.

## Compared

| | hyprglass | dynOS |
|---|---|---|
| Shape of the edge | exponential falloff, or a quarter ellipse ("lens edge") | the drop's own surface, worked out for each size |
| Bending | strength in pixels; Snell in "lens edge" only | one law, in proportion to the size of the pane |
| Colour fringe | an amount one chooses | fine, and only where the picture is pressed together |
| Readable text | an extra layer, measured on an 8 x 8 grid, off by default | guaranteed for each pixel, always on |
| Odd shapes | follows any outline (distance field from the panel's alpha) | rounded boxes, capsules, circles |
| Glass over glass, video | watches what is drawn below | the compositor's own damage tracking |
| Settings | very many | five: clearness, blur, blurCards, bend, solid |

## Taken over, as ideas

No code was copied.

- A pattern behind text is pressed together instead of being cut off (`glassTone`).
- Blurred glass gets back some of the colour that blurring takes away.
- The picture of a pane is kept until something behind it changes. Ours is kept in parts, and what a surface changes on itself does not count.

## Worth doing later

- Follow any outline, for shapes that are not a box.
- More frost where windows lie behind the glass and less over the wallpaper.
- Several panes of one surface also in the old way (turned, or in a picture of a desktop): there they share one outline.
