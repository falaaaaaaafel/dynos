# The office and studio apps: where the work stands

Seven open-source apps of the ArtCraft Team, built from source as parts of dynOS. Theorem (documents, from WordCraft), Tensor
(sheets, GridCraft), Parallax (slides, DeckCraft), Chroma (pictures, PhotoCraft), Momentum (video, FilmCraft), Vector (drawings,
VectorCraft), Kinetic (motion, EffectCraft).

## How it works

- `apps/NAME.conf` pins the version and lists the patches, `patches/` holds our changes, `dynos/` is the crate with what all
  seven share (look, menus of the island, signs of the keys, export). `prepare.py` puts them together, `words.py` renames.
- Every changed default is behind `craft_dynos::here()`; elsewhere the apps behave as their authors meant.
- `patches/libs` is for the shared libraries, `patches/libs/APP` where one app has another version of them.

## Build and test

All of it runs on GitHub, nothing on a computer of one's own:

    gh workflow run build-crafts.yml -R OWNER/dynos --ref crafts -f apps="theorem tensor"
    gh run download RUN -R OWNER/dynos -n crafts-results-theorem      # logs and pictures
    python3 tests/crafts/words_test.py                                # here, in a second

One run per app is best: each is finished by itself. A change in `tests/` builds nothing again (minutes). A change in `patches/`,
`dynos/` or `words.py` builds the apps it touches again: 20 to 70 minutes each, side by side.
`tests/crafts/roundtrip.py` makes, changes, saves and opens files again; `window_test.py` drives the window in a headless desktop,
with Vulkan and with OpenGL, and takes the pictures. The artifact `crafts-NAME` holds the package.

## State of commit 488fad3 (all seven build)

| App | Files | Window (Vulkan, OpenGL) | Open |
|---|---|---|---|
| Tensor | 16 of 16 | 28 of 28, 28 of 28 | nothing |
| Parallax | 6 of 6 | 28 of 28, 28 of 28 | the test makes a file and reads it again; editing an existing one is not in it |
| Theorem | 15 of 15 | 27 of 28 | a row "Join us on Discord" in About |
| Momentum | 13 of 13 | one text | "Join the ArtCraft Discord" in the list of shortcuts |
| Chroma | stopped after 3 | 26 of 28 | first names on the page of themes; the test's second picture was indexed |
| Vector | 8 of 9 | 24 of 28 | 12 to 20 % of a core at rest, 18 ms a frame, EPS colours are written as CMYK |
| Kinetic | 6 of 6 | 28 of 28 | upstream issue 4795: runs out of memory on Intel graphics with 8 GB. Stays out of the image |

Repaired after it, not built yet: all rows of this table except the EPS and Kinetic; shortcuts that the desktop keeps for itself
(`profile/airootfs/usr/share/dynos/keys/taken.json`) are shown with ⌃ or ⌥; the encoder of an export is started by `dynos-render
--background` where that program is there.

## Next three steps

1. Build all seven from the newest commit of `crafts` and read the results: every check has to be `ok`.
2. Look at the pictures of each app (`NAME-file.png` and `NAME-file-light.png`): colours, names, no "Ctrl".
3. Put the green ones into the image: `dynos-crafts-NAME` in `profile/packages-common.txt`, the artifact in `build-iso.yml`,
   the kinds of files in `mimeapps.list`. An app that is not green stays out, and LibreOffice, GIMP, Kdenlive or Inkscape does
   its work.
