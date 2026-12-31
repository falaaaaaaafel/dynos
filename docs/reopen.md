# Windows are back after a restart

After a restart, a shutdown, a crash or an empty battery the same apps are open again: their windows where they were, as large
as they were, on the same desktop, in the same order, and the keyboard where it was. A window that was in the Dock is in the
Dock. The app in front starts first, the others behind it with a fifth of the processor each.

The question before a restart has a tick for it, "Reopen windows when logging back in". It stays as it was chosen last
(`reopenWindows` in `~/.config/dynos/desktop.json`), and it is on until somebody says otherwise.

| What | Who |
|---|---|
| writes down what is open, and starts it again | `shell/desktop/Reopen.qml`, with `Reopen.js` for everything that can be decided without a screen |
| has a place ready before a window is there | `/usr/share/dynos/reopen.lua` in the compositor: a rule for the next window of each app |
| folders in Vault, tabs in Quantum, documents in Prism, films in Photon | the apps themselves: `desk.keep(…)` and `desk.before`, see `packages/apps/common/Held.hpp` |
| tabs of Firefox | `/usr/lib/firefox/dynos.cfg`: `resume_session_once`, only for this one start |
| tabs of Chromium and its relatives | `--restore-last-session` |
| files of any other app | the files it was started with, from its command line |

Everything lies in `~/.local/state/dynos/reopen`, which only its owner can read: `windows.json`, and a folder for each session with
what the windows of our apps hold. Titles are never written down. What belongs to earlier sessions is thrown away once their
windows are back.

- Nothing runs for this, and nothing looks again and again. The shell hears of windows anyway; 2.5 s after the last one came, went
  or moved it writes the file, if it is another one. That also keeps out what happens while the computer shuts down in another way
  than by the question: the shell is gone before the time is up.
- An app that somebody quit is not there after 2.5 s, and does not come back.
- Before an app is started, that is written down; when its window has stayed for 10 s, it is crossed out. Twice in a row without
  the second, and the app is left out once. A notification says so.
- Who clicks or types on the way keeps the keyboard. An app that is asked for in the Dock before its turn comes at once.
- `$XDG_RUNTIME_DIR/dynos-leaving` holds the session while it ends. The windows close one by one then, and by this file apps know that
  nobody closed them: ours leave their lists alone, and Firefox quits with all its windows instead of losing all but one.
- Not written down: private windows of Firefox, Picture in Picture, the terminal that drops from the top, windows whose app has no
  entry in the menu.
- Commands in Quantum do not run again, only `ssh` and the command of a profile: what somebody typed or an updater did must not
  happen twice.

`tests/desktop/reopen_test.py` checks the rules, with the compositor's part in a small stand-in for it.
