# Apps for Windows, Android and macOS: where the work stands

31 December 2026, branch `other-apps`. "Proven" means: a photo of the app's own main window, taken in the virtual machine with the desktop of dynOS. Everything else is listed as not proven, also when it looks likely.

## How it is built
- `dynos-app` (`profile/airootfs/usr/local/bin`, its parts in `usr/local/lib/dynos/elsewhere`): opens a file, asks before it fetches anything, makes the entry in Horizon, removes the app. `windows.py`, `android.py`, `mac.py`; `restart.py` (macOS on this disk) and `vm.py` (a virtual machine) are only ways out for Mac apps.
- Windows: Wine, with DXVK and our `packages/windows` (names of keys in menus). Android: APKLayer (`packages/apklayer`), fetched parts pinned in `usr/share/dynos/android.json`. Mac: Darling, pinned in `usr/share/dynos/mac.json`. Its makers keep a nightly build for about a week only; `mac.py` then takes the newest one.
- Nothing of the three runs or is loaded while no such app is open.

## How it is tested
- `gh workflow run test-desktop.yml --ref other-apps -f iso_run=52859578318 -f variant=full -f parts='["windows","android","mac"]'`: the desktop in a virtual machine, apps opened by two clicks on their files (`tests/apps/*.sh`). Results: artifacts `desktop-results-windows`, `-android`, `-mac`.
- `test-mac-apps.yml` starts by itself when `tests/apps/mac-table.sh` or `mac-apps.txt` changes: 22 free Mac apps in Darling and in Scion on a bare screen, with a table of causes (artifact `mac-table`). It fails when no app showed a window. Run 52867515201 is green and proves nothing: that version of the script had ended its own screen.
- `try.yml` with `tests/apps/try.sh` is a workbench for one question at a time. Remove both before merging.

## Windows
| App | State | Proof |
|---|---|---|
| 7-Zip 26.07 (`.msi`) | installs through its wizard, is entered in Horizon | run 52862247587, `w-02` to `w-05`; its main window was not photographed yet |
| Notepad++ 8.9.9.1 | main window opens, text can be typed | `w-08`, `w-09` |
| LibreOffice 26.8.4 (`.msi`, 376 MB) | installs, Writer opens with a document window | `w-22`, `w-24` |
| Dear ImGui example (Direct3D 11) | draws with DXVK and with Wine's own way, 24 to 27 frames a second on a processor | `w-17`, `w-18` |
| ILSpy 11.3 (.NET 10, WPF) | opens, but only the lower left quarter of the window is drawn | `w-16` |
| KeePass 2.62 (.NET Framework) | only its first question was seen | `w-13` |
| Krita 5.3.5 | only its splash was seen | `w-19` |

Not proven: saving, closing and opening again. The test typed a wrong path, because the slow machine repeated keys ("Path does not exist"), and the welcome window of LibreOffice took the keys. Spotlight did not find 7-Zip right after its installation: the island watches the folder of a person's apps only if it is there at login; `dynos-session` makes it now.

Next: 1. read the run of the repaired test. 2. ILSpy: `try.sh` draws it in seven ways and says which one fills the window. 3. Menus of .NET apps still say Ctrl: they draw their menus themselves, and `menus.c` cannot see them.

## Android
Nothing is proven yet: no window of an Android app has been photographed. APKLayer's own part was set up once in a trial (101 s). In the desktop tests the question "To open “editor”, dynOS needs its Android part" came up, but the Return key of the test did not reach it, so nothing was fetched. The test now clicks the button when Return is not heard, and notes who has the keyboard.

Next: 1. read the run of the repaired test. 2. `editor.apk`, then `nikki-arm64.apk` (only for ARM). 3. If the screen of the virtual machine cannot show it (it has no graphics card, `vkms` stands in), try it on the Mac itself: double-click any `.apk`.

## Mac
**Proven: downloaded Mac apps open and draw their window in Darling** (run 52892792287, a photo of each, all looked at). They were started by a script on a bare screen. **Not proven: using one** (a click, a text, a saved file), and opening one by two clicks in the desktop of dynOS.

| App | What the photo shows, or what stopped it |
|---|---|
| Platypus, ScummVM (i386), Luanti, Chocolate Doom (its launcher) | the main window, fully drawn, nothing in front |
| KeePassXC, Transmission, Stella, HandBrake, Sloth, MacPass | the main window, with a first question or the open panel in front. The rows of Sloth's list have no text |
| VLC, OBS | only the first question; the main window was not seen |
| Hex Fiend 2.18.1 | `Library not loaded: /System/Library/Frameworks/Tcl.framework/Versions/8.5/Tcl` |
| CMake, Pencil2D | `not key value coding-compliant for the key _buttonCell` (Qt draws a combo box) |
| DB Browser for SQLite | `-[NSOpenGLContext pixelFormat]: unrecognized selector` |
| Boop | `Failed to decode an instance of class IBCustomCell`; its file gives the hint NSCell, which Darling does not follow |
| MacDown | the decoder of `NSCustomTouchBarItem` is a stub; repaired by Darling's makers on 29 December, after the build that we use |
| TextMate | `cannot create data from nil url`, from its About window |
| MacVim | `Unrecognized selector -[__NSMessageBuilder isKindOfClass:]` |
| LocalSend, RustDesk | `failed to load LLVM 21`, so no Metal, so no window (Flutter) |
| Scion, all apps | not judged: the table counted a window that was left over; repaired, not run again |

Written for these causes, and **not tried in Darling yet**: `packages/mac` (`more.c`: the missing parts of AppKit; `tcl.c`: a Tcl.framework that only says it cannot), and LLVM 21 from Arch's archive, which is fetched with Darling (`mac.json`).

Other people report in Darling's app list that LocalSend, Luanti, VLC, CMake, OBS and RustDesk run in it. That is their word, not our proof.

Next: 1. run `test-mac-apps.yml` again: which of the eleven open with `packages/mac` and LLVM 21? 2. `tests/apps/mac.sh`: two clicks on the file in the desktop, then one thing done in each. 3. Take a newer build of Darling when there is one (`mac.json`), and run the table before trusting it.

macOS in a virtual machine and macOS on this disk have never been started from dynOS. Apple allows a virtual machine only on a Mac, so it cannot be tried in the cloud.

## To be tried on the Mac
- Speed, memory and battery of all three with the real graphics card; numbers from the virtual machine are only relative.
- Sound, microphone, camera, and games over DXVK on the Iris Plus 645.
- "Open in macOS…": the restart, and the way back (hold Option while starting).
