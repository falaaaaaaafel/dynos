# State of printing (31 December 2026)

How it works: `packages/printing/DRIVERS.md`. How it is tested: `drivers.sh` (every kind of driver prints a page and an empty page) and `computer.sh`
(a virtual machine with imitated printers), both started by `.github/workflows/test-printers.yml`.

## Proven in a virtual machine (run 52866317158)

- 13 imitated USB printers each got a queue, the right driver, A4 and a note. A page arrived in the printer's own language from nine of them (whether Gutenprint's were black was not looked at).
- AirPrint and IPP Everywhere printers in the network got a queue by themselves in 2.3 s, with colour, both sides and paper of their own.
- IPP over USB: `ipp-usb` starts with the cable, one queue, a page goes through, and it ends when the cable is pulled out.
- An older network printer that announces itself is offered, added without a password, and prints.
- GTK 3, Qt 6, LibreOffice, Chromium, Firefox and `dynos-printers print` print. Their dialogs show the printer.
- "Paper is empty" is said once, and the page is printed when there is paper. A scanner is found and gives its page.
- People at the computer may change printers, others may not, and nothing answers from the network. The print service ends after the last page.

## Open

- CUPS 2.4.21 (OpenPrinting/cups issue 1857) made Epson's driver and the receipt driver print empty pages, and can make Gutenprint print black ones.
  `lines.c` and the filter `dynos-raster` repair that (first in 75e792b, not in the image of 31 December, which has ed7b4b2). Not proven yet: look
  at the newest run of the test. A queue that the older version made is renewed when its printer is plugged in, or the computer starts with it.
- GTK 4, printers that are only found by SNMP, and printing over the network after sleep failed in that run. The causes that were found are repaired
  in the test (a session without WAYLAND_DISPLAY, a network without a broadcast address); the one after sleep is not known.
- Drivers in `filters.tsv` that still say FAILED have to be left out in `printer-index`.
- The makers' closed software (HP, Canon, Samsung, Brother) was never got or run: that needs the user's yes to their licences. The way it
  is got was proven with a stand-in archive.
- No real printer was used. System Settings has no list of older network printers yet: it should call `dynos-printers near --json` and `add ADDRESS`.
- `test-bars.yml` on this branch only starts this test. Take main's version.
