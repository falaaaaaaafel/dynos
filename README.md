# dynOS 0.2

Linux for the MacBookPro15,4 (13", 2019, T2 chip) with the [DynoShell](https://github.com/falaaaaaaafel/dynoshell) desktop. macOS stays; dynOS uses the free space next to it.

**Status:** never booted on a real Mac yet. The virtual machine test cannot check Wi-Fi, Bluetooth, Touch ID, Touch Bar, sound, camera, and sleep, so try it first without installing.

| Variant | Kernel | What it is for |
|---|---|---|
| `full` | Arch + [KaiT2en](https://github.com/kaiT2en/KaiT2en-Arch) drivers | Touch ID, custom Touch Bar, precision trackpad, sound DSP |
| `safe` | [t2linux](https://wiki.t2linux.org) | The more mature fallback, without Touch ID |

## 1. Build
On GitHub: **Actions > Build dynOS ISO > Run workflow**. Every ISO is first tested in a virtual machine: it is booted, installed on a mock copy of this Mac's disk, and then the installed system is booted. ISOs that pass appear under **Releases**.

On an Arch computer: `sudo build/build-iso.sh full`. Quick check without building: `bash tests/check.sh`

## 2. Prepare the Mac (no USB drive)
1. Make sure your fingerprint is already registered in macOS. Linux cannot register it.
2. Download all files of one release to Downloads, then double-click `mac/prepare-installer.command`. It saves the ISO and the firmware on the exFAT partition and creates a small partition `DYNOSBOOT` in the free space. No partition is deleted.
3. Restart while holding Command-R. Open **Utilities > Startup Security Utility** and choose **No Security**. This lowers the Mac's boot security.

Prefer a USB drive? Use `mac/write-usb.command`, and also allow **booting from external media**.

## 3. Try it first
Hold **Option** while starting up, then choose **Install dynOS** or **EFI Boot**. Open **Quantum**, the terminal in the Dock, and run `dynos-check`, then try the sound, the microphone, and closing the lid for 10 minutes. If something important fails, do not install; try the `safe` variant.

## 4. Install
Open **Install dynOS**: choose a place, create an account, install. The macOS partitions, the EFI partition, and the partitions that the installer uses are never offered.

Once dynOS runs well, you may delete `dynos.iso` from the exFAT partition. As long as it is there, you can use the installer again to reinstall.

After the installation the Option menu has two dynOS entries: the system and its installer. If both are called **EFI Boot**, pick one; if the installer opens, restart and pick the other. The Mac still starts macOS when Option is not held.

## After installing
Open **Constants**, the settings app in the Dock. Phones and printers are under Bluetooth & Devices, the Apple Account and apps for Windows and Android under General. Some steps still have to be done on the phone, such as accepting the Bluetooth pairing.

- Touch ID, the light of the keys and a Touch Bar that follows the app in front ([docs/touchbar.md](docs/touchbar.md), full variant): Constants > Touch ID, Keyboard & Trackpad, Touch Bar
- Trackpad gestures: Constants > Keyboard & Trackpad

## Apps for Windows, Android and macOS
Double-click the file. The first app of a kind says what that kind needs and how large it is; from then on the app has its place in Horizon and in the Dock, a window like every other, and leaves with **Remove from dynOS…** in its menu in the Dock.

| | Files | What runs them | Fetched once |
|---|---|---|---|
| Windows | `.exe` `.msi` | Wine, with DXVK for Direct3D 8 to 11. Games from Steam run in Proton. | nothing |
| Android | `.apk` `.apks` `.xapk` | APKLayer: Android's own libraries on this kernel. Apps that are only for ARM are translated. | 0.8 GB |
| macOS | `.dmg` `.pkg` `.app` | Darling: Apple's open system libraries, and free ones for the rest. For Intel and Universal apps. | 0.4 GB |

All three run natively: no virtual machine, and nothing of them stays in the memory when the last of these apps is closed. `dynos-app` does the same in a terminal.

Darling does not run every Mac app. When one does not open, dynOS offers the macOS on this disk: the app is handed over, the Mac restarts once and opens it there. Double-click `mac/open-from-dynos.command` in macOS once for that. Without it the app lies on the exFAT partition, in `dynOS/Open in macOS`.

## Limits that cannot be solved
- iOS apps keep running on the iPhone and show up in a dynOS window. While that window is open, the laptop's Bluetooth mice and keyboards stop working.
- iCloud works in the browser; calendars, contacts, and mail through Thunderbird. iCloud Keychain and Handoff are not available. Passwords use Bitwarden.
- Mac apps that Darling cannot run need the macOS on this disk. Apps that are only for Apple silicon run nowhere on an Intel Mac.
- Copyrighted video may show up black on the iPhone screen.

## Ideas and data of others
- Many things that the island and the Dock can do follow ideas of [Tepi](https://github.com/odlaver/tepi) (MIT, (c) 2026 R. Revaldo Vabiansyah), a program for Windows. No code of it is in here.
- Quick Share speaks through `rqs_lib` of [Packet](https://github.com/nozwock/rquickshare) (GPL-3.0); see `docs/quickshare.md`.
- The places for the prayer times and the names of towns (`build/make-towns.py`) come from [GeoNames](https://www.geonames.org) (CC BY 4.0).

## Risks
- The T2 driver repos do not sign their packages, and the disk is not encrypted.
- DynoShell and KaiT2en-Arch were only created in December 2026. Phone Use is still alpha.
- UxPlay and Phone Use are built just for the ISO, so `pacman` does not update them.
- Wrong DSP settings can damage the speakers. Start at a low volume.
- Touch ID may stop working after a forced shutdown, until you log in to macOS once.
