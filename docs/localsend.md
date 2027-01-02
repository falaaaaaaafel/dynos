# LocalSend

Files go to and from every phone and computer on the same network that has the free [LocalSend](https://localsend.org) app: iPhone, iPad,
Android, Windows, macOS, Linux. dynOS speaks its protocol itself; there is no app to open here. It took the place of AirDrop, which needs a
radio link of Apple that was never steady on this hardware.

| Part | What it does |
|---|---|
| `packages/localsend` (`dynos-localsend`) | the protocol, both directions, in Rust. `serve` is the service, `browse` and `send` are what the panel starts; they say lines of JSON |
| `dynos-localsend.service` | runs in the session of the person, never as root. `dynos-localsend off` stops it for good, `on` brings it back |
| The panel Send to Device (`panels/SendTo.qml`, `dynos-share FILE...`) | the devices that LocalSend and Quick Share have found, in one list |
| Control Center, and Constants > Bluetooth & Devices > LocalSend | the same switch twice |

**Send:** choose Send to Device for a file on the desktop, in a stack or in Vault, then the device. Once more on the device stops it.

**Receive:** open LocalSend on the phone and choose this computer. A question comes up here with the name, the files and their size. What
arrives lies in Downloads, beside what was there.

## What others can do
- Only addresses that stay inside of a network are answered, by the firewall (port 53317, TCP and UDP) and by the program.
- Nothing is written before a yes. One question at a time, four in a minute from one device, eight from all. After a minute without an
  answer it is a no. While the screen is locked it is a no at once, and the person reads that later.
- A name is only a name: one that leads out of the folder is refused, signs that are not seen are taken out, and a file that is there is never
  overwritten. What is not whole is never seen in Downloads, and goes when the connection breaks, somebody stops it, or at the next start.
- Everything is encrypted. Each side has a certificate that it made itself; its SHA-256 is announced, and whoever cannot show it is cut off.
  Devices with encryption turned off are not shown.
- The program shuts itself in before it listens (Landlock): it reads the system, and writes Downloads and its own state. Nothing else of the
  person is there for it, not even to read. What is sent is read by the short program that the panel starts.

Anybody in the same network can see that a computer of this name is there. In a network that is not trusted, turn it off.

## Finding
Nothing is sent while nobody looks, apart from one call when the network is new. While the panel is open it calls out to everybody
(224.0.0.167), and who hears it answers. Where such calls do not get through, each of the 253 neighbours is asked once, and again every half
minute as long as nobody is found.

## What the specification does not say
The app (1.19) asks for a certificate from the one who sends, too, and takes `register` and `prepare-upload` only when it is the one of the
fingerprint in the request. Who takes a question back calls `cancel` without a session. Who stops something that it receives calls `cancel`
on the sender.

## Left out
The PIN, downloads with a browser, IPv6, and text messages as such: a text arrives as a file.

## Test
`cargo test` in `packages/localsend`, and `tests/localsend_test.py`: two computers with a cable that can be made as bad as a Wi-Fi. With
`DYNOS_LOCALSEND_REFERENCE` the command line program of LocalSend itself takes part. **Not tested: a real phone.**
