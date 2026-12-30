# Newton

Five scenes for the first version of dynOS, each as a light and a dark picture with the same composition. The shapes come from formulas, not from a brush. What was chosen by eye is listed at the end.

Render (macOS, 2560 x 1600). The numbers are the pictures: light 0 2 4 6 8, dark 1 3 5 7 9.

    swiftc -O render.swift -o render
    ./render newton.metal OUTPUT 2560 1600 64 jpg 0 1             # prism
    ./render newton.metal OUTPUT 2560 1600 256 jpg 2 3 4 5 8 9    # rings, orbits, wells
    ./render newton.metal OUTPUT 2560 1600 800 jpg 6 7            # cradle: the blurred far ball needs more samples

Shared by all scenes:

- The dynOS square is the superellipse |x|^4.6 + |y|^4.6 = 1. The exponent is a fit to `assets/logo.svg` (root mean square residual 0.0012 over 191 points).
- Wavelengths of 380 to 730 nm go through the CIE 1931 color matching functions (fit by Wyman, Sloan and Shirley, 2013) to linear sRGB. The mean of the range is set to white.

## prism

A thin white beam enters the dynOS square of glass, seen from above, and leaves at a corner as a spectrum.

- Glass: Schott N-SF11, Sellmeier equation n^2 = 1 + sum B l^2 / (l^2 - C), l in micrometers. B = 1.73759695, 0.313747346, 1.89878101; C = 0.013188707, 0.0623068142, 155.23629. n is 1.861 at 380 nm, 1.785 at 587.6 nm and 1.769 at 730 nm.
- 131072 rays, each with its own wavelength, follow Snell's law n1 sin a = n2 sin b. Fresnel's formula for light polarized in the plane of the table splits their energy.
- The rounded rim bends the view of the table by the same law, for three wavelengths.
- This is the first half of Newton's experimentum crucis: one prism that splits white light. The second prism is left out to keep the picture calm.

## rings

A lens with the outline of the dynOS square lies on flat glass. The rings are circles at the center, where the lens is a sphere, and turn square toward the rim.

- Gap t = r^2 / 2R, with l R = 0.040 at l = 1000 nm (unit: picture height).
- The gap passes T = 1 / (1 + F sin^2(2 pi t / l)), F = 4 r0 / (1 - r0)^2, and reflects 1 - T. The faces reflect r0 = 0.20 (dark) and 0.16 (light), like glass with a thin coating; bare glass (0.04) gives fainter rings.
- Dark shows the reflected light, with a dark center. Light shows mostly the light that passes, with a bright center. The two are complements.

## orbits

Newton's cannonball: shots from one mountain, all level, each with 0.1 more launch energy than the one before.

- r = r0 q / (1 + (q - 1) cos a), q = (v / vc)^2, vc = circular speed at the mountain top. Solved for q, this gives the one launch that reaches a point, so the lines are exact.
- q < 1 falls or is a low ellipse, q = 1 is the circle, 1 < q < 2 an ellipse, q = 2 the escape (parabola), q > 2 a hyperbola. The two bright lines are q = 1 and q = 2.
- Brightness follows 1 / speed, the time spent at each point, as in a long exposure.
- The air is single Rayleigh scattering, coefficients in the ratio 5.8 : 13.5 : 33.1 (red, green, blue), density exp(-h / H). Mountain and air are drawn far too high for a real planet.

## cradle

Five steel balls, ray traced with up to 12 reflections, Schlick's form of Fresnel's law and a real lens opening. The far ball swings on a string of 10 ball radii, at 0.42 rad. The lamp is a dynOS square, so every ball shows one.

## wells

Newton's first Query in the Opticks: do bodies act upon light at a distance? 120 streams of light fall past three masses.

- a = - sum G M d / (d^2 + s^2)^(3/2), s = 0.01, G M = 0.022, 0.011 and 0.0035, start speed 1. Leapfrog steps, 4096 for each stream.
- Color follows the gain in speed: blue is undisturbed, red has fallen deep. A stream that hits a body ends.
- This is Newton's mechanics. Einstein's deflection is twice as large.

## Chosen by eye

Exposure, base colors and camera glow; how strongly light inside clear glass shows (0.16); the coating of the exit corner (0.04 of the bare reflection); the cone of 0.004 rad that joins the rays into one fan; contact shadows; the brightness of the air along the horizon; the fading of strings and streams toward the menu bar and the Dock.

## Rules for the desktop

The top 40 px and the bottom 100 px stay even, for the menu bar and the Dock. Check this again after any change of composition.
