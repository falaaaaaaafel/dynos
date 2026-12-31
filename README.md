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

- Touch Bar buttons (full variant): `~/.config/kait2en-touchbar/keys.toml`
- Trackpad gestures: Constants > Keyboard & Trackpad

## Limits that cannot be solved
- iOS apps keep running on the iPhone and show up in a dynOS window. While that window is open, the laptop's Bluetooth mice and keyboards stop working.
- iCloud works in the browser; calendars, contacts, and mail through Thunderbird. iCloud Keychain and Handoff are not available. Passwords use Bitwarden.
- Mac apps with a graphical interface cannot run yet.
- Copyrighted video may show up black on the iPhone screen.

## Risks
- The T2 driver repos do not sign their packages, and the disk is not encrypted.
- DynoShell and KaiT2en-Arch were only created in December 2026. Phone Use is still alpha.
- Tether, UxPlay, and Phone Use are built just for the ISO, so `pacman` does not update them.
- Wrong DSP settings can damage the speakers. Start at a low volume.
- Touch ID may stop working after a forced shutdown, until you log in to macOS once.
