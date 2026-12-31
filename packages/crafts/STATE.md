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
| Parallax | 6 of 6 | 28 of 28, 28 of 28 | nothing |
| Theorem | 15 of 15 | 27 of 28 | a row "Join us on Discord" in About |
| Momentum | 13 of 13 | one text | "Join the ArtCraft Discord" in the list of shortcuts |
| Chroma | stopped after 3 | 26 of 28 | first names on the page of themes; the test's second picture was indexed |
| Vector | 8 of 9 | 24 of 28 | 12 to 20 % of a core at rest, 18 ms a frame, EPS colours are written as CMYK |
| Kinetic | 6 of 6 | 28 of 28 | upstream issue 4795: runs out of memory on Intel graphics with 8 GB. Stays out of the image |

Repaired after it: all rows of this table except Kinetic; shortcuts that the desktop keeps for itself
(`profile/airootfs/usr/share/dynos/keys/taken.json`) are shown with ⌃ or ⌥; the encoder of an export is started by `dynos-render
--background` where that program is there.

`tests/crafts/work_test.py` is new and has not run yet: it opens a file in the window, changes it, tries to close it unsaved, saves,
has another program read the file and opens it again. `-f built_by=RUN` tests the packages of an
earlier run and builds nothing; with several apps from several runs: `-f built_by="theorem=RUN tensor=RUN"`.

## What other parts of dynOS have to add

`profile/airootfs/usr/share/dynos/keys.conf`, before the four apps of the group are in the image: they nudge and trim with Option
and an arrow, which the general lines turn into Control and an arrow.

    group studio = org.dynos-crafts.Chroma org.dynos-crafts.Momentum org.dynos-crafts.Vector org.dynos-crafts.Kinetic
    studio: super+left = ctrl+left                studio: alt+left = alt+left
    studio: super+right = ctrl+right              studio: alt+right = alt+right
    studio: super+up = ctrl+up                    studio: alt+up = alt+up
    studio: super+down = ctrl+down                studio: alt+down = alt+down
    studio: super+shift+left = ctrl+shift+left    studio: alt+shift+left = alt+shift+left
    studio: super+shift+right = ctrl+shift+right  studio: alt+shift+right = alt+shift+right
    studio: super+shift+up = ctrl+shift+up        studio: alt+shift+up = alt+shift+up
    studio: super+shift+down = ctrl+shift+down    studio: alt+shift+down = alt+shift+down
    studio: super+backspace = ctrl+backspace      studio: alt+backspace = alt+backspace
    studio: super+delete = ctrl+delete            studio: alt+delete = alt+delete

(Two columns only here; in the file each stands on a line of its own.)

`.github/workflows/build-iso.yml` and `publish-updates.yml`: a job `crafts` that uses `build-crafts.yml` with the green apps
(`permissions` of the caller need `actions: read`; `publish-updates.yml` has only `contents: write` now), `crafts` in the `needs` of
the job that follows, and there, before the packages are used:

      - uses: actions/download-artifact@v4
        with: {pattern: "crafts-[!r]*", path: prebuilt-crafts}      # not the results
      - run: mv prebuilt-crafts/*/dynos-crafts-*.pkg.tar.zst prebuilt/

`build/build-packages.sh`: `crafts` in the list of its third line; it then takes all `dynos-crafts-*` out of `prebuilt`. Only with
PREBUILT: the seven are built by `packages/crafts/build.sh`, not there.

`profile/packages-common.txt`: `dynos-crafts-theorem` and so on, one line for each green app. LibreOffice stays for what the tests do not
prove: .doc, .xls, .ppt, .odp, and .odt and .ods, which are read but whose way back is not tested.

Theorem is there already in `mimeapps.list` and in the Dock (`shell/desktop/Settings.qml`); both do nothing where it is not installed.

`profile/airootfs/etc/xdg/mimeapps.list`, only for kinds whose way there and back is proven:

    application/vnd.openxmlformats-officedocument.wordprocessingml.document=org.dynos-crafts.Theorem.desktop;libreoffice-writer.desktop
    application/vnd.openxmlformats-officedocument.spreadsheetml.sheet=org.dynos-crafts.Tensor.desktop;libreoffice-calc.desktop
    application/vnd.openxmlformats-officedocument.presentationml.presentation=org.dynos-crafts.Parallax.desktop;libreoffice-impress.desktop
    image/vnd.adobe.photoshop=org.dynos-crafts.Chroma.desktop
    application/x-filmcraft=org.dynos-crafts.Momentum.desktop

`profile/airootfs/usr/share/dynos/apps.conf`: nothing, the packages bring their names, pictures and kinds of files themselves.

## Next three steps

1. Test the packages of the runs 52892373170 (Theorem), 52892393241 (Tensor), 52892415758 (Parallax), 52892436839 (Chroma) and
   52892456772 (Momentum) with `built_by`, then build from the newest commit, Vector too: every check has to be `ok`.
2. Look at the pictures of each app (`NAME-file.png` and `NAME-file-light.png`): colours, names, no "Ctrl".
3. Put the green ones into the image: `dynos-crafts-NAME` in `profile/packages-common.txt`, the artifact in `build-iso.yml`,
   the kinds of files in `mimeapps.list`. An app that is not green stays out, and LibreOffice, GIMP, Kdenlive or Inkscape does
   its work.
