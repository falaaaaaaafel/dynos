# What a Mac does, and what dynOS does

Four words say how far each thing is:

- **proven**: a test in the virtual machine does it and looks at the result.
- **written**: it is there and its own tests pass, but no whole system has shown it yet.
- **Mac only**: it needs this MacBook, so only the real one can prove it.
- **missing**: it is not there.

`tests/qemu/desktop.sh` and `tests/test-vm.sh` are the tests meant here. Whoever changes a line in this file has seen the result.

## The desktop

| macOS | dynOS | State |
|---|---|---|
| Menu bar | The menus of every app are in the island; Option opens them | proven |
| Apple menu | The menu with the logo: About This Mac, Constants, Recent Items, Force Quit, Sleep, Restart, Lock | proven |
| Dock: magnify, hide, badges, progress, minimize into it, folders as fan or grid | the same, and `Dock` in Constants | proven |
| Mission Control, windows of one app, Show Desktop | F3, Control + Down, F11, four fingers | proven |
| Spaces | Desktops; four fingers, Control + number | proven |
| Launchpad | Horizon: all apps | proven |
| Spotlight | Horizon, Command + Space: apps, files, settings, emoji, sums, units, times, commands | written |
| Hot corners | Four of them, in Constants | proven |
| Files on the desktop, Clean Up, Sort By, Quick Look, new names | the same | proven |
| Stacks: Use Stacks, Group Stacks By, turning through a pile | the same; also by size, a pile keeps its place, one Undo for all of it, old files are put away | written |
| Disks on the desktop, Eject | the same, also by dropping one on the Trash | proven, on the Trash: written |
| Open With, Undo on the desktop | the same; Undo works after Vault has ended | written |
| Zoom, halves and quarters at the edges of the screen | the same, with the glass that shows the place first | proven |
| Picture in Picture | On every desktop, without a bar | proven |
| Zoom of the whole screen | Option + Command + plus, minus, 8; Command and a pinch | written |
| Optimized battery charging, charge limit | `Charging` in Constants > Battery: half speed above 80 %, stop at 80 %, or full speed (`usr/local/lib/dynos/charging`) | written |
| Reopen windows when logging back in | the same, also after a crash or an empty battery (`docs/reopen.md`) | written |
| Notifications, Control Center | the same | proven |
| The question for an administrator's permission | the same: the app, what it wants, Touch ID or the password | written |
| Choosing what an app sees of the screen | One screen or one window | written |
| Force Quit | Option + Command + Escape | proven |
| Screenshots and screen recording | Shift + Command + 3, 4, 5 | written |
| Emoji and symbols | Control + Command + Space | written |
| Widgets | | missing |
| Stage Manager | | missing |
| Two apps beside each other in full screen | Two halves fill a desktop; there is no full screen for two | missing |
| Accents by holding a key | Another keyboard layout has them | missing |

## Keyboard and trackpad

| macOS | dynOS | State |
|---|---|---|
| Command in every app | `docs/keys.md` | proven, with 24 apps from four sources |
| Three fingers drag, four fingers change the desktop | the same, and Command + three moves the window from anywhere in it. Fingers may land and leave one after the other, and a thumb may rest (`packages/libinput`) | proven with simulated hands |
| Thumb and fingers together: Launchpad | Five fingers that close open Horizon; five that open close it, or show the desktop; four only swipe, and over Horizon that closes it | proven with simulated hands |
| Pinch, rotate, two fingers back and forth | as the app knows them | Mac only |
| Force Touch, haptic clicks | The trackpad clicks by itself; the second, harder press does nothing | Mac only |
| Touch Bar | Follows the app in front, the player, the timer, the screenshot bar and Mission Control; sliders under the finger; F1 to F12 with fn; five buttons of your own, dragged there in Constants ([how](touchbar.md)). Apps cannot bring controls of their own | Mac only |
| Touch ID | For the lock screen, permission dialogs and `sudo`, each with a switch; the sensor learns a finger in macOS, Constants adds it here | Mac only |
| Keyboard light | Sixteen steps even to the eye, off after a time, with the light in the room | Mac only |

## Apps

| macOS | dynOS | State |
|---|---|---|
| Finder | Vault | proven |
| Terminal | Quantum | proven |
| System Settings | Constants | written |
| Preview | Prism | written, on its branch |
| QuickTime Player | Photon | written, on its branch |
| Siri | Dynio, on this computer, without an account | proven without a microphone |
| App Store, Activity Monitor, Disk Utility, Clock, Calendar, Photos, Music, Notes, Maps, Time Machine, Font Book, Passwords | Nova, Entropy, Mass, Pendulum, Epoch, Spectra, Resonance, Quark, Meridian, Tachyon, Lattice, Bitwarden | proven |
| Calculator, TextEdit, Photo Booth, Archive Utility | Sigma, Axiom, Focal; Vault unpacks what is opened | proven but for the camera and the archives |
| Pages, Numbers, Keynote | LibreOffice; Theorem, Tensor, Parallax are being built | proven / written |
| Contacts | In Epoch's program (Thunderbird) | written |
| Voice Memos | Photon records sound | written |
| Dictionary, Books, Stocks, Weather, Home, News, Podcasts | Dynio knows the weather; the others are web pages or in Nova | missing |

## With an iPhone

| macOS | dynOS | State |
|---|---|---|
| AirDrop | LocalSend in the same place: sends to and receives from iPhones, iPads, Macs, Android phones and PCs that have the free LocalSend app, over the Wi-Fi that both are in; AirDrop itself needs a radio link of Apple that was never steady here | Between Apple devices, without an app |
| AirPlay to this Mac | uxplay | Mac only |
| Continuity Camera | | missing |
| Personal Hotspot by cable | Works by itself when the phone allows it | Mac only |
| Photos from a cable | Vault and Spectra | Mac only |
| iCloud | Web pages; mail, calendars and contacts in Thunderbird | needs the owner's sign-in |
| Handoff, Universal Clipboard, iPhone Mirroring with touch, Apple Pay, Messages and FaceTime as apps | Apple's servers accept only Apple's devices. The screen of the phone can be shown in a window | cannot be done |

## The system

| macOS | dynOS | State |
|---|---|---|
| Installation beside macOS, without a USB stick | the installer | proven |
| Updates that can be taken back | A copy of the system before each; the last one is in the start menu | proven for one that breaks something, the others: written |
| FileVault | The owner decided against it | left out |
| Firewall | On from the start: a program that listens is not reached from the network, `dynos-firewall open PORT` lets one in, `dynos-firewall off` and `on` turn it off and on; all three stay as chosen after a restart. LocalSend, Quick Share, the iPhone's screen, printers, hotspot and containers have their openings (`usr/share/dynos/firewall.nft`) | `tests/firewall_test.py`; not yet on the Mac |
| Accessories ask before they connect | What is plugged into USB while the screen is locked waits for the unlocking; what was there before stays, also after sleep. Constants > Bluetooth & Devices turns it off (`usr/local/lib/dynos/usb-lock`) | `tests/usb_lock_test.py`; not yet on the Mac |
| Private Wi-Fi address | Another one for each network, the same each time (`usr/share/dynos/iwd/main.conf`). While it looks for a network the real one can still be seen | `tests/wifi_address_test.py`; on the Mac it connects, and has the same address after sleep |
| Updates only from Apple | Our packages are signed on the owner's computer (`tools/signing-key.sh`, `tools/sign-updates.sh`), and an installed dynOS changes over by itself. The keys are on that computer only, in a folder of root: signing takes the password or Touch ID. They have no password of their own and the disk is not encrypted, so whoever has the disk has them, and if it is lost both keys are. The drivers of KaiT2en come without a signature | `tests/signing_test.py`, with `unshare -r` in the place of sudo; there is no key yet |
| Sleep, battery, sound, camera, Wi-Fi, Bluetooth | T2 drivers | Mac only |
| Printing without drivers | being built | written, on its branch |
| Apps of Windows, Android and macOS | being built | written, on its branch |
