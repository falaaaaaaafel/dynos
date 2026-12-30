#!/usr/bin/env bash
# Shows the boot screen in a window and takes pictures of it. Run as root in an Arch container: tests/boot.sh OUT
set -u
here=$(cd -- "$(dirname -- "$0")/.." && pwd); out=${1:-/tmp/boot}; mkdir -p "$out"; failed=0
pacman -Syu --noconfirm --needed plymouth xorg-server-xvfb xorg-xwininfo imagemagick gtk3 >/dev/null 2>&1 || exit 1
cp -r "$here/profile/airootfs/usr/share/plymouth/themes/dynos" /usr/share/plymouth/themes/; mkdir -p /etc/plymouth; cp "$here/profile/airootfs/etc/plymouth/plymouthd.conf" /etc/plymouth/
Xvfb :7 -screen 0 1280x1024x24 >/dev/null 2>&1 & export DISPLAY=:7; sleep 2
say() { if eval "$2"; then echo "OK     $1"; else echo "FAILED $1"; failed=$((failed+1)); fi; }
# How much of the logo is lit: bright pixels, against those of the whole logo.
lit() { magick "$1" -colorspace gray -threshold 80% -format '%[fx:w*h*mean]' info: | cut -d. -f1; }
shot() { import -window root "$out/$1.png"; }
# Its window needs a terminal that belongs to it. The machines of GitHub have a serial console, which would get text only.
start() { script -qfc "plymouthd --no-daemon --mode=$1 --debug --debug-file=$out/$1.log --kernel-command-line='quiet splash plymouth.ignore-serial-consoles'" /dev/null >/dev/null 2>&1 & sleep 2; plymouth show-splash; }
# As from the second start on: Plymouth remembers when each part was ready the last time.
mkdir -p /var/lib/plymouth; for part in 1 2 3; do for i in {1..20}; do awk -v n=$(( (part-1)*20+i )) -v s="step-$part-$i" 'BEGIN { printf "%.3f:%s\n", (n + 20) / 80, s }'; done; done > /var/lib/plymouth/boot-duration
start boot; sleep 0.5; shot boot-0
for part in 1 2 3; do for i in {1..20}; do plymouth update --status="step-$part-$i"; sleep 0.1; done; shot "boot-$part"; done
sleep 1; shot boot-end; plymouth quit --retain-splash; pkill plymouthd; sleep 1; rm -f /var/lib/plymouth/boot-duration
start shutdown; sleep 0.2; shot end-0; sleep 1.5; shot end-1; sleep 4.5; shot end-2; plymouth quit; pkill plymouthd
for f in boot-0 boot-1 boot-2 boot-3 boot-end end-0 end-1 end-2; do echo "INFO   $f: $(lit "$out/$f.png") bright pixels"; done
grep -iE "error|parse|script" "$out"/*.log | grep -iE "error|unexpected|expected" | head
say "the logo is there from the beginning" '[[ $(magick "$out/boot-0.png" -format "%[fx:maxima>0.1]" info:) == 1 ]]'
say "it is nearly whole at the end" '(( $(lit "$out/boot-end.png") > 9 * $(lit "$out/end-0.png") / 10 ))'
say "it fills up" '(( $(lit "$out/boot-0.png") < $(lit "$out/boot-1.png") && $(lit "$out/boot-1.png") < $(lit "$out/boot-2.png") && $(lit "$out/boot-2.png") < $(lit "$out/boot-3.png") && $(lit "$out/boot-3.png") <= $(lit "$out/boot-end.png") ))'
say "it runs empty when dynOS ends" '(( $(lit "$out/end-0.png") > $(lit "$out/end-1.png") && $(lit "$out/end-1.png") > $(lit "$out/end-2.png") && $(lit "$out/end-2.png") < 50 ))'
(( failed )) && echo "$failed failed." || echo "All passed."; exit $((failed > 0))
