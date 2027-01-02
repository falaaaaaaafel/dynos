# Quick Share with Android phones

Files go to and from Android phones on the same Wi-Fi, without an app on the phone, an account, or a code to scan.

| Part | What it does |
|---|---|
| `packages/quickshare` (`dynos-quickshared`) | the protocol: finds phones (mDNS), sends, receives. Lines of JSON, no window, no service |
| `/usr/local/bin/dynos-quickshare` | asks before anything comes in, puts files into Downloads beside what is there, tells phones over Bluetooth that somebody is sharing |
| `dynos-quickshare.service` | runs only while receiving is on, for ten minutes; it is never started by itself |
| The share panel (`panels/AirDrop.qml`) | Apple devices and Android phones together |
| Constants > Bluetooth & Devices > Quick Share | the switch for receiving |

**Send:** share a file as with AirDrop. The phone appears when its Quick Share is open, or by itself when Bluetooth is on here. Both show
the same number of four digits.

**Receive:** turn the switch on, and choose this computer on the phone. The question shows who, which files, how much, and the number.

## What is open when
Nothing listens on the network unless receiving is on; then one port does, at a number that changes, for ten minutes. The search runs only
while the share panel is open. Bluetooth is used only if it is on already, and what is sent over it has no name in it. What a sender calls
its files never becomes part of a path: the library gets numbers, and the names are checked like those of AirDrop.

## The library
`rqs_lib` of Packet (GPL-3.0), at a fixed commit. `names.patch` repairs two things that it did wrong: a name such as `../../.bashrc` was
written there after a yes, and two files of one name became one. To go when Packet has both. rquickshare itself, where it comes from, has
not changed since June 2025.

## Test
`tests/quickshare_test.py` lets it send to itself in a network of its own. **Not tested: a real phone**, the Bluetooth signal, and two
computers that find each other.
