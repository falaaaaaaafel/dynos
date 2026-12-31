# The Touch Bar

`packages/touchbar` draws the bar of a MacBook Pro with a T2 chip. It runs in the service of `t2-touchbar` (KaiT2en), which brings
the panel, the devices and the rules for who may use them; a file beside that service (`dynos.conf`) puts our program in. Remove
the file, and the bar of `t2-touchbar` is there again.

## What it shows

Every row reads the same way: on the left what goes back, in the middle what you are working on, on the right what can be done
with it. Always in the same places: esc, then at the right what runs by itself (a timer, music, a recording) and your own buttons.

| When | The row |
|---|---|
| an app is in front | its own shortcuts and the name of what is open; browsers show their tabs (Firefox), Vault the file that is chosen |
| text is written | undo, copy and paste or bold and italic, emoji |
| a film fills the screen, or there is nothing else | the player with a line to go along |
| the timer runs, or rings | pause, one more minute, stop |
| the screenshot bar is open | photo or video, what of the screen, take |
| Mission Control | the desktops |
| Dynio listens | that it does, and a way to end it |
| Command is held | the same buttons with their names and shortcuts |
| fn is held | F1 to F12 (or the other way round: Constants > Touch Bar) |
| the screen is locked | light, sound and the player; nothing of what was open |

A slider opens under the finger that touched its button and follows it at once, one to one. Two fingers anywhere on the bar change
the volume, three the brightness.

The bar goes dark when it was not used for the time that was chosen, whatever is typed or moved elsewhere; for the last fifth of that
time it is dim. The first touch only lights it up. What asks for an answer lights it and keeps it lit: Dynio, the screenshot bar, a
timer that rings, Touch ID, Mission Control, fn or Command while it is held. Who comes back after a minute finds it lit.

## How it knows

Nothing is asked again and again. The bar sleeps until one of these says something:

| From | What |
|---|---|
| Hyprland's event socket | the window in front, its title, desktops, Mission Control |
| D-Bus | players, the sensor for the finger, the light of the keys, what is chosen in Vault |
| the island, over `dynos-bar.sock` | the levels, the timer, the screenshot bar, Do Not Disturb, the lock, whether somebody is there |
| Firefox, over `dynos-tabs.sock` | the names of the tabs, never those of a private window |
| the keyboard | fn and Command only; the kernel is told to keep every other key from this program |

`~/.config/dynos/touchbar.json` holds the settings and counts as soon as it is written:

```json
{ "strip": ["light", "sound", "dynio", { "label": "Letters", "run": "theorem" }],
  "first": "app", "lit": 60, "lamp": "keys", "click": true }
```

`strip`: up to five buttons, by the words in `src/wish.rs` or with a command. `first`: `app` or `keys` (F1 to F12). `lit`: seconds,
0 for always. `lamp`: `dim`, `bright`, or `keys` for as light as the keys are: each of their sixteen steps is an equal step for the eye,
and without any light on the keys the bar can still be read.

## Looking at it without a Touch Bar

`dynos-touchbar --sheet bar.ppm` writes every state, in the real size, below one another. `tests/touchbar` runs the whole program with a
folder in place of the devices. `tests/touchbar/light_test.py PROGRAM` plays the island and a finger, and
looks when the bar is lit, dim and dark.
