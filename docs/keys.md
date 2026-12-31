# No Ctrl on the screen

dynOS has a Command key, and no app may tell a person to press "Ctrl". Apps come from Arch, Flathub or a web page, so the
word is changed where all of them pass by, not in each app.

| Where the word comes from | What changes it | Files |
|---|---|---|
| Any text drawn with a font of the system | the fonts: a rule in each draws `Ctrl+Shift+P` as ⇧⌘P | `sign-keys`, `keys/signs.ttf`, `keys/taken.json` |
| Texts of GTK, Qt, Chromium, Firefox, LibreOffice | their files with texts, and a plug-in for Qt | `label-keys`, `build/make-labels.py` |
| A web page or Electron app with a font of its own | a script in each page | `keys/keys.js`, `dynos/firefox/Keys.sys.mjs`, `build/make-extension.py` |
| Quantum | the terminal itself, which keeps each cell in its place | `packages/apps/quantum/src/Page.cpp` |

The layers know of each other: a sign that a file of texts has put in the place of Ctrl has an invisible plus behind it
(U+2064), by which the fonts tell it from a real Command. So an app is right with one of them and complete with both.

`sign-keys` and `label-keys` run when pacman or Flatpak has changed something (hooks 35 and 91, `dynos-keys.path`), and at
the end of the installation.

## Which sign
Ctrl is drawn as ⌘. Where the desktop keeps that shortcut for itself (`taken.json`: ⌘Tab, ⌘H, ⌘Space and the like), the key
for the app is Control, and ⌃ is drawn. A terminal hears Control itself, so there it is always ⌃. What an app hears for ⌘ is
in `keys.conf`.

## What it means for texts
The letters stay in the file, and only their drawing changes: "Ctrl+C" typed in a letter looks like ⌘C on this computer, is
copied and saved as "Ctrl+C", and looks like "Ctrl+C" on another. A PDF made here holds the drawing, thus ⌘C. In a terminal
the sign takes as many cells as the word.

## What stays
Pictures and PDFs that hold the word, and programs that draw without the fonts of the system: games, Wine, Java with its own
fonts, Blender. Terminals that draw each letter alone (foot, Alacritty, xterm). Apps in a packed image that cannot be written
to (snaps, AppImages) get the fonts. Firefox, Thunderbird and Chromium in such an image also get the script, because they look
into `/etc/firefox`, `/etc/thunderbird`, `/usr/share/chromium` and, as a snap, into the person's `~/snap/chromium`; an Electron
app looks nowhere, so there a page with a font of its own keeps the word.

## Test
`.github/workflows/test-keys.yml` opens real apps twice, as they come and with all this, and reads both pictures: the first
has to have the word, the second must not. `tests/keys_test.py` tests the rules in the fonts and the script letter by letter.
