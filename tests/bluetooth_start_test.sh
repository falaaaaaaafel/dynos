#!/bin/bash
# Bluetooth that did not answer at the start is asked again, and what runs is left alone.
set -uo pipefail
start=$(dirname "$(realpath "$0")")/../profile/airootfs/usr/local/lib/dynos/bluetooth-start; bad=0
say() { if [ "$1" = 0 ]; then echo "ok   $2"; else echo "FAIL $2"; bad=1; fi; }
# A computer with the two halves of the chip, whose Bluetooth takes its driver at the try of this number.
run() {
    box=$(mktemp -d); mkdir -p "$box/devices/0000:01:00.0" "$box/devices/0000:01:00.1" "$box/drivers/hci_bcm4377"
    echo 0x14e4 | tee "$box/devices/0000:01:00.0/vendor" > "$box/devices/0000:01:00.1/vendor"
    echo 0x4488 > "$box/devices/0000:01:00.0/device"; echo "${2:-0x5fa0}" > "$box/devices/0000:01:00.1/device"
    [ "$1" = 0 ] && touch "$box/devices/0000:01:00.1/driver"
    mkfifo "$box/drivers/hci_bcm4377/bind"; : > "$box/asked"
    # Holds the pipe open, so that a try is a line and never an end of the file.
    ( exec 3<> "$box/drivers/hci_bcm4377/bind"; n=0; while read -r half <&3; do n=$((n + 1)); echo "$half" >> "$box/asked"; [ "$n" = "$1" ] && touch "$box/devices/$half/driver"; done ) & local kernel=$!
    DYNOS_PCI=$box DYNOS_PAUSE=0.1 timeout 10 bash "$start" > "$box/said" 2>&1; code=$?
    sleep 0.1; kill "$kernel"; wait "$kernel" 2> /dev/null; asked=$(sort -u "$box/asked" | tr '\n' ' '); times=$(wc -l < "$box/asked"); there=$([ -e "$box/devices/0000:01:00.1/driver" ]; echo $?); said=$(cat "$box/said"); rm -r "$box"
}
run 2; [ "$there$code" = 00 ] && [ "$asked" = "0000:01:00.1 " ]; say $? "it is asked until it answers, and Wi-Fi is not touched ($times times)"
run 99; [ "$code" = 1 ] && [ "$times" = 4 ] && [[ $said == *"does not answer"* ]]; say $? "one that never answers is said, not hidden"
run 0; [ "$code" = 0 ] && [ -z "$said" ]; say $? "one that runs is left alone"
run 1 0x1234; [ "$code" = 0 ] && [ "$times" = 0 ]; say $? "another card of the same maker is not asked"
exit $bad
