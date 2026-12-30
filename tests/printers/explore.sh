#!/usr/bin/env bash
# Temporary: facts about the packages. Not kept.
set -uo pipefail
out=$1; mkdir -p "$out"; export LC_ALL=C.UTF-8
pacman -Syu --noconfirm --needed git jq base-devel cups cups-filters hplip gutenprint foomatic-db foomatic-db-engine foomatic-db-ppds foomatic-db-nonfree foomatic-db-nonfree-ppds ghostscript usb_modeswitch cmake python dpkg rpm-tools unzip rsync > "$out/pacman.log" 2>&1
cd /tmp; curl -fsS https://deb.debian.org/debian/dists/sid/main/source/Sources.xz | xz -d > Sources
curl -fsS https://deb.debian.org/debian/dists/sid/main/binary-amd64/Packages.xz | xz -d > Packages
python3 - "$out" <<'P'
import re,sys
out=sys.argv[1]
def parse(f):
    for b in open(f,encoding="utf-8").read().split("\n\n"):
        r={};k=None
        for l in b.split("\n"):
            if l[:1]in" \t": r[k]=r.get(k,"")+"\n"+l
            elif ":" in l: k,v=l.split(":",1); r[k]=v.strip()
        if r: yield r
names={}
for r in parse("/tmp/Packages"):
    if r["Package"].startswith("printer-driver") or r["Package"] in("openprinting-ppds","foomatic-db-compressed-ppds","hpijs-ppds","magicfilter","cups-filters"): names[r.get("Source",r["Package"]).split()[0]]=1; print(r["Package"],r["Version"],r.get("Installed-Size"),r["Size"],r.get("Source",""),"|",r.get("Description",""),file=open(out+"/debian-packages.txt","a"))
with open(out+"/debian-sources.txt","w") as o:
    for r in parse("/tmp/Sources"):
        if r["Package"] in names: print(r["Package"],r["Version"],r["Directory"],r["Checksums-Sha256"],file=o)
P
mkdir -p "$out/debian"; while read -r p v d; do for f in $(awk -v p="$p" '$1==p{on=1} on&&/^ [0-9a-f]{64}/{print $3} on&&!/^ /&&$1!=p{on=0}' "$out/debian-sources.txt" | grep -E 'debian.tar|diff.gz|orig.tar'); do
    curl -fsS -o "/tmp/$f" "https://deb.debian.org/debian/$d/$f"; case $f in *.debian.tar.*) mkdir -p "/tmp/deb-$p"; tar -C "/tmp/deb-$p" -xf "/tmp/$f"; mkdir -p "$out/debian/$p"; cp -r /tmp/deb-$p/debian/{copyright,control,rules,patches} "$out/debian/$p/" 2>/dev/null;; esac; done; done < <(grep -vE '^ ' "$out/debian-sources.txt" | awk '{print $1,$2,$3}')
rm -rf "$out/debian/cups-filters" "$out/debian/hplip" "$out/debian/gutenprint"
ls -la /tmp/*.tar.* > "$out/debian-files.txt"
# the free ones that Debian has not
mkdir -p "$out/other"; cd /tmp; for r in ondrej-zary/carps-cups madlynx/ricoh-sp100 sv99/rastertokpsl-re mounaiban/captdriver agalakhov/captdriver RinWate/zj-58 klirichek/zj-58 philpem/printer-driver-ptouch OpenPrinting/splix Truenomaxs/canon-ufrii-lt matrix-org/none alexpevzner/none; do n=${r/\//_}; git clone -q "https://github.com/$r" "o-$n" 2>/dev/null || { echo "none $r"; continue; }
  git -C "o-$n" log -1 --format="$r %H %ci" >> "$out/other/commits.txt"; mkdir -p "$out/other/$n"; ( cd "o-$n"; ls -R | head -150 > "$out/other/$n/ls.txt"; find . -maxdepth 2 \( -iname 'read*' -o -iname 'copy*' -o -iname 'licen*' -o -iname 'news*' \) -size -100k -exec cp --parents {} "$out/other/$n/" \; ); done
# device IDs in the packages: hplip's models, the PPDs
cp /usr/share/hplip/data/models/models.dat "$out/"; tar -xOf /usr/share/usb_modeswitch/configPack.tar.gz 2>/dev/null | head -5; tar -tf /usr/share/usb_modeswitch/configPack.tar.gz | grep -iE '^(\./)?(03f0|04b8|04a9|04f9|0924|04e8)' > "$out/modeswitch.txt"; grep -n -iE 'hp |laserjet|printer' -A3 /usr/lib/udev/rules.d/40-usb_modeswitch.rules >> "$out/modeswitch.txt"
cat /usr/share/licenses/foomatic-db-nonfree-ppds/COPYING > "$out/nonfree-copying.txt" ; ls -R /usr/share/cups/model | head -100 > "$out/models-ls.txt"; find /usr/share/cups/model /usr/share/ppd -type f | awk -F/ '{print $5"/"$6"/"$7}' | sort | uniq -c > "$out/ppd-dirs.txt"
# how small they fold
mkdir /tmp/fold; cd /tmp/fold; i=0; find /usr/share/cups/model /usr/share/ppd -type f -name '*.gz' | sort | while read -r f; do n=$(echo "${f#/usr/share/}" | tr / +); zcat "$f" > "/tmp/fold/${n%.gz}"; done; du -sb /tmp/fold; ls | wc -l
{ du -sb /tmp/fold; echo "tar.xz -9e all:"; tar -c . | xz -9e -T0 --lzma2=dict=128MiB | wc -c; echo "zstd -19 --long=27:"; tar -c . | zstd -19 --long=27 -T0 | wc -c; } > "$out/fold.txt" 2>&1
grep -hoaE '^\*(1284DeviceID|NickName|cupsFilter2?|FoomaticRIPCommandLine):.*' -r /tmp/fold | sed 's/:.*filter\///' | grep cupsFilter | sort | uniq -c | sort -rn | head -60 > "$out/ppd-filters.txt"
gs -h > "$out/gs.txt"; mkdir -p "$out/foomatic"; cp -r /usr/share/foomatic/db/source/driver "$out/foomatic/"; tar -C /usr/share/foomatic/db/source -cJf "$out/foomatic/printer.tar.xz" printer
# closed drivers from their makers
mkdir -p "$out/makers" /tmp/m; cd /tmp/m; UA='Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36'
take() { curl -A "$UA" -fsSL --retry 2 -m 300 -o "$1" "$2" && echo "$1 $(stat -c %s "$1") $(sha256sum < "$1" | cut -c1-64) $2" || echo "FAILED $1 $2"; }
{ take hplip-plugin.run https://developers.hp.com/sites/default/files/2026-12/hplip-3.26.10-plugin.run; take hplip-plugin-op.run https://www.openprinting.org/download/printdriver/auxfiles/HP/plugins/hplip-3.26.10-plugin.run
take ufr2.tar.gz http://gdlp01.c-wss.com/gds/8/0100007658/51/linux-UFRII-drv-v640-m17n-05.tar.gz; take cnij2.tar.gz https://gdlp01.c-wss.com/gds/4/0100012534/01/cnijfilter2-source-6.81-1.tar.gz
take capt.tar.gz http://gdlp01.c-wss.com/gds/6/0100004596/05/linux-capt-drv-v271-uken.tar.gz
take uld.tar.gz http://downloadcenter.samsung.com/content/DR/201704/20170407143829533/uld_V1.00.39_01.17.tar.gz; take uld-hp.tar.gz https://ftp.hp.com/pub/softlib/software13/printers/SS/SL-M4580FX/uld_V1.00.39_01.17.tar.gz
take dcpt310.deb https://download.brother.com/welcome/dlf103618/dcpt310pdrv-1.0.1-0.i386.deb; take dcpt310.rpm https://download.brother.com/welcome/dlf103619/dcpt310pdrv-1.0.1-0.i386.rpm; take dcpt420w.deb https://download.brother.com/welcome/dlf105168/dcpt420wpdrv-3.5.0-1.i386.deb; take brscan4.deb https://download.brother.com/welcome/dlf105200/brscan4-0.4.11-1.amd64.deb
take escpr.rpm https://download-center.epson.com/f/module/d3003be6-1230-4495-a683-b627604d565c/epson-inkjet-printer-escpr-1.8.10-1.src.rpm; take escpr2.tar.gz https://download-center.epson.com/f/module/9d94d78a-8f8c-44da-adbb-4b9026bcf218/epson-inkjet-printer-escpr2-1.2.44-1.tar.gz
take e201207w.rpm https://download-center.epson.com/f/module/b8a33304-c230-438f-9802-5b67fc912996/epson-inkjet-printer-201207w-1.0.2-1.src.rpm; take e201401w.rpm https://download-center.epson.com/f/module/ca9fe1cd-31cc-4ebb-ae11-def0fbe7ac6e/epson-inkjet-printer-201401w-1.0.2-1.src.rpm; take e201310w.rpm https://download3.ebz.epson.net/dsc/f/03/00/15/64/77/6f825c323a9f4b8429e3f9f0f4e9c50b1b15f583/epson-inkjet-printer-201310w-1.0.1-1.src.rpm
take pantum.zip https://github.com/ArticExploit/pantum-driver/releases/download/1.1.123/Pantum.Ubuntu.Driver.V1_1_123.zip; } | tee "$out/makers/taken.txt"
open_() { mkdir -p "x-$1"; bsdtar -C "x-$1" -xf "$2" 2>/dev/null; ( cd "x-$1"; for _ in 1 2 3; do find . -type f \( -name '*.tar.*' -o -name '*.tgz' -o -name '*.deb' -o -name '*.rpm' \) | while read -r f; do mkdir -p "$f.d"; bsdtar -C "$f.d" -xf "$f" 2>/dev/null && rm "$f"; done; done; find . -type f | head -1500 > "$out/makers/$1.files"; mkdir -p "$out/makers/$1"; find . -type f \( -iname '*licen*' -o -iname 'copying*' -o -iname '*eula*' -o -iname 'readme*' -o -name '*.spec' -o -iname 'plugin.spec' -o -iname 'postinst' -o -iname 'cupswrapper*' \) -size -200k -exec cp --parents {} "$out/makers/$1/" \; ; find . -iname '*.ppd*' -type f | head -400 | while read -r p; do echo "$p | $( (zcat -f "$p") 2>/dev/null | grep -aE '^\*(1284DeviceID|NickName|cupsFilter)' | tr '\n' ' ')"; done > "$out/makers/$1.ppds"; ); }
for f in ufr2.tar.gz cnij2.tar.gz capt.tar.gz uld.tar.gz uld-hp.tar.gz dcpt310.deb dcpt420w.deb brscan4.deb escpr.rpm escpr2.tar.gz e201207w.rpm e201401w.rpm e201310w.rpm pantum.zip; do [[ -f $f ]] && open_ "${f%%.*}" "$f"; done
for f in hplip-plugin.run hplip-plugin-op.run; do [[ -f $f ]] && { head -c 20000 "$f" | strings | head -20 > "$out/makers/${f%.run}.head"; sh "$f" --target "/tmp/m/x-${f%.run}" --noexec --nox11 >/dev/null 2>&1; ls -la "x-${f%.run}" > "$out/makers/${f%.run}.files"; cp "x-${f%.run}"/{license.txt,plugin.spec} "$out/makers/" 2>/dev/null; }; done
chmod -R a+rX "$out"
