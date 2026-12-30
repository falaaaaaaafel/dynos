# Liquid glass

How dynOS draws glass, and what was learned from hyprglass.

## Ours

One pane is a drop lying on a level surface. Its shape follows from surface tension and gravity (`dynos/Optics.hpp`,
`physics/Optics.js`), light goes through it by Snell's law with the real index of crown glass for each colour, and the
edge mirrors by Fresnel's formulas (`dynos/liquidglass.glsl`). There are two places that draw it:

| Where | Who draws it | Files |
|---|---|---|
| Panels, menus, the Dock | the compositor, in place of Hyprland's "acrylic" blur | `packages/hyprland/dynos/Glass.*`, `acrylicfinish.frag` |
| Controls inside a window | the app, over a picture of its own content | `look/LiquidGlass.qml`, `look/GlassGround.qml` |

There is no plug-in: the code is part of our compositor and of our apps.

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
| Bending | strength in pixels; Snell in "lens edge" only | Snell at both surfaces, always |
| Colour fringe | an amount one chooses | the dispersion of BK7 glass |
| Readable text | an extra layer, measured on an 8 x 8 grid, off by default | guaranteed for each pixel, always on |
| Odd shapes | follows any outline (distance field from the panel's alpha) | rounded boxes, capsules, circles |
| Glass over glass, video | watches what is drawn below | the compositor's own damage tracking |
| Settings | very many | few: light or dark, clearness, contrast, shine |

## Taken over, as ideas

No code was copied.

- The glass looks at its surroundings and not only at one pixel. A pattern behind text is pressed together instead of
  being cut off (`glassReadable`, `worst`).
- Blurred glass gets back some of the colour that blurring takes away.

## Worth doing later

- Follow any outline, for shapes that are not a box.
- More frost where windows lie behind the glass and less over the wallpaper.
- Several panes in one panel.
