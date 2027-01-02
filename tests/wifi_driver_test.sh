#!/bin/bash
# Which driver of Wi-Fi is taken: ours from the second start on, the kernel's own where it was asked for or where ours brings no Wi-Fi.
set -uo pipefail
here=$(dirname "$(realpath "$0")")/../profile/airootfs/usr/local/lib/dynos/wifi-driver; box=$(mktemp -d); trap 'rm -r "$box"' EXIT; bad=0
ok() { if "${@:2}"; then echo "ok   $1"; else echo "FAIL $1"; bad=1; fi; }
k=$(uname -r); mkdir -p "$box/bin" "$box/net/wlan0/device" "$box/drivers/brcmfmac" "$box/modules/$k/updates/dynos"; : > "$box/modules/$k/updates/dynos/brcmfmac.ko.zst"
for t in depmod modprobe; do printf '#!/bin/sh\necho "%s $*" >> %s\n' $t "$box/said" > "$box/bin/$t"; done; printf '#!/bin/sh\necho same\n' > "$box/bin/modinfo"; printf '#!/bin/sh\n' > "$box/bin/sleep"; chmod +x "$box/bin/"*
sed "s#/etc/depmod.d#$box/etc#g; s#/var/lib/dynos#$box/var#g; s#/usr/lib/modules#$box/modules#g; s#/sys/class/net#$box/net#g; s#/sys/module/brcmfmac#$box/module#g" "$here" > "$box/wifi-driver"
run() { : > "$box/said"; PATH="$box/bin:$PATH" bash "$box/wifi-driver" "$@" > "$box/out" 2>&1; }
there() { ln -sfn "$box/drivers/brcmfmac" "$box/net/wlan0/device/driver"; }; gone() { rm -f "$box/net/wlan0/device/driver"; }
choice=$box/etc/dynos-wifi.conf never=$box/var/wifi-driver-stock
there; run check; ok "the first start takes ours for the next one" test -e "$choice"; ok "  and cuts no connection for it" test -z "$(grep modprobe "$box/said")"
run check; ok "the second start finds Wi-Fi with it" test -e "$choice" -a ! -s "$box/said"
run stock; ok "the kernel's own, where it is asked for" test ! -e "$choice" -a -e "$never"; run check; ok "  and it stays at that" test ! -e "$choice"
run ours; ok "ours again" test -e "$choice" -a ! -e "$never"
gone; run check; ok "no Wi-Fi with ours: the usual one is back" test ! -e "$choice" -a -e "$never"; ok "  at once" grep -q "modprobe brcmfmac" "$box/said"
there; run check; ok "  and the next start does not try it once more" test ! -e "$choice"
rm -f "$never"; rm "$box/modules/$k/updates/dynos/brcmfmac.ko.zst"; run check; ok "a kernel that ours is not built for keeps its own" test ! -e "$choice" -a ! -s "$box/said"
exit $bad
