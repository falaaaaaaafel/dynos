# Printers in dynOS

A printer is plugged in, or is in the Wi-Fi, and can be printed on. This is how, in the order in which it is tried.

| The printer | What dynOS does | Who does it |
|---|---|---|
| speaks AirPrint, IPP Everywhere or Mopria, in the network | a queue without a driver, from what the printer says of itself | `finder` hears of it through Avahi, `printer-setup network` makes the queue |
| the same, on a USB cable | the same | `ipp-usb` (started by udev, ends when the printer is pulled out) puts it into the network of this computer |
| older, on a USB cable | a queue with the best free driver | udev starts `printer-setup usb`; it compares the printer's device ID (IEEE 1284) with `/var/lib/dynos-printers/index.tsv` |
| needs software that only its maker may give away | a note asks once; "Get It" gets it from the maker, checked by its SHA-256 | `printer-get`, `makers.tsv`, `makers-printers.tsv` |
| older, in the network | is offered, and added with one click | `dynos-printers near`, `dynos-printers add` |
| none of these | a note says that there is no driver | |

A driver is chosen by the model; if no driver names it, by a near relative (`relatives.tsv`); if there is none, by the language that
the printer says it speaks (PostScript, PCL, PCL XL, ESC/P-R, HBP, ESC/POS, ZPL, EPL). In the last two cases the note asks to print one page.
Of several drivers the free one comes first, then the one that was made for this very family (`FAMILIES` in `printers.py`).

## The drivers

Arch has `hplip` (HP), `gutenprint` (Epson, Canon and others), `cups` and `cups-filters`. The package `dynos-printing` adds, all built from source:

| Driver | For | Licence |
|---|---|---|
| epson-escpr | Epson inkjets with ESC/P-R: L1110, L3110, L3150, L3250, ET, WF, XP | GPL-2.0-or-later |
| brlaser | Brother lasers with HBP: HL-L2320D, HL-1110, DCP-1510, DCP-L2540DW, and relatives by Lenovo and Fuji Xerox | GPL-2.0-or-later |
| splix | Samsung and Xerox lasers with SPL: ML-2160, SCX-3400, M2020, Phaser 3020; HP Laser 1003–1008 | GPL-2.0-only |
| foo2zjs | HP LaserJet P1102, M12, M1132, 1020 (this one needs its firmware from HP), Konica Minolta, Oki, Dell | GPL-2.0-or-later |
| captdriver | Canon LBP2900, LBP3000, LBP3010 to LBP3150. Its authors call it experimental | GPL-3.0-or-later |
| carps | Canon imageCLASS MF with CARPS | GPL-3.0-only |
| rastertokpsl-re | Kyocera FS-1020MFP, FS-1040 and their relatives | Apache-2.0 |
| zj-58 | receipt printers of 58 and 80 mm with ESC/POS | BSD-2-Clause |
| ptouch, dymo | label printers by Brother and DYMO | GPL-2.0-or-later |
| c2esp, m2300w, min12xxw, pnm2ppa, rastertosag-gdi, fxlinuxprint, oki | Kodak ESP, Minolta, old HP DeskJets, Ricoh SP 1000S/1100S, Fuji Xerox, Oki | GPL |
| cnijfilter2, the part under the GPL | Canon PIXMA of the years 2015 and later. It needs Canon's libraries, which come on request | GPL-2.0-or-later |
| foomatic's PPDs | about 7000 PPDs by the makers for PostScript and PCL XL printers, and those for the drivers above | MIT, GPL, and licences that allow passing on but not changing |

11,600 PPDs are 800 MB as text. `fold.py` folds them into one file of 8 MB, from which one is read in a tenth of a second.
What a driver needs and is not in the system is not listed, so that no printer gets a queue that cannot print.
Some LaserJets (1018, 1020, P1005 and relatives) forget their own program when they are switched off. Their queue waits while they are off
(`dynos-printer-gone.service`), and when they are back they get HP's file before the first page.

Most drivers get the page as a picture from libcups. Since CUPS 2.4.21 it gives out one whole line at a time and nothing else, and drivers that ask
for a part of a line or for many lines printed black or empty pages: Gutenprint, Epson's, the receipt printers, perhaps some of the makers'.
`lines.c` stands between them and libcups and answers as before; the filter `dynos-raster` in the PPD of each queue starts the driver with it. It can go when Gutenprint and the makers' drivers ask for whole lines.

## What runs

Without a printer: `finder` (a small program in C that sleeps until Avahi hears of a printer), and nothing else. CUPS is started by its socket when
something is printed and ends a minute after the last page. It listens on no port, and it shares nothing.
Whoever sits at the computer (the groups `users` and `wheel`) sets printers up without a password, because the socket tells CUPS who asks.
The group `lp` may not: the programs that read documents are in it.

## When something is renewed

- cups: whoever takes `lines.c` out runs `tests/printers/drivers.sh` first; it finds a black or an empty page.
- hplip: HP's plug-in fits one version only. Put the new version's address and checksum into `makers.tsv`; until then dynOS says that it comes with the next update.
- a driver: its version and checksum in `PKGBUILD`, and a higher `pkgver`: an installed dynOS takes only what has a higher number. `TRIAL=1 build/build-packages.sh FOLDER printing` goes on after a driver that does not build and shows all that do not.
- `makers.py` writes `makers-printers.tsv` from the lists of printers in the makers' archives.

`tests/printers` proves it: every kind of driver prints a page into a file, and a virtual machine gets imitated printers on imitated cables.
