#!/usr/bin/env bash
# Temporary: facts about the packages. Not kept.
set -uo pipefail
out=$1; mkdir -p "$out"; export LC_ALL=C.UTF-8; exec 2> >(tee "$out/errors.txt" >&2)
pacman -Syu --noconfirm --needed git jq base-devel cups cups-filters hplip gutenprint foomatic-db foomatic-db-engine foomatic-db-ppds foomatic-db-nonfree foomatic-db-nonfree-ppds ghostscript python cpio avahi libtiff jbigkit 2>&1 | tail -3
pacman -S --noconfirm --needed base-devel cups cups-filters hplip gutenprint foomatic-db-ppds foomatic-db-nonfree-ppds ghostscript python git jq avahi jbigkit > "$out/pacman.log" 2>&1
cd /tmp; curl -fsS https://deb.debian.org/debian/dists/sid/main/source/Sources.xz | xz -d > Sources
python3 - "$out" <<'P'
import sys
out=sys.argv[1]
want="brlaser c2050 c2esp cjet dymo-cups-drivers epson-inkjet-printer-escpr foo2zjs fxlinuxprint m2300w min12xxw pnm2ppa printer-driver-indexbraille printer-driver-oki ptouch-driver pxljr rastertosag-gdi splix foomatic-db".split()
with open(out+"/debian-sources.txt","w") as o:
    for b in open("/tmp/Sources",encoding="utf-8").read().split("\n\n"):
        r={};k=None
        for l in b.split("\n"):
            if not l: continue
            if l[0] in " \t": r[k]=r.get(k,"")+"\n"+l
            elif ":" in l: k,v=l.split(":",1); r[k]=v.strip()
        if r.get("Package") in want:
            for l in r["Checksums-Sha256"].split("\n"):
                if l.strip(): s,n,f=l.split(); print(r["Package"],r["Version"],s,n,r["Directory"]+"/"+f,file=o)
P
while read -r p v s n f; do case $f in *.dsc|*.asc) continue;; esac; b=${f##*/}; curl -fsS -o "/tmp/$b" "https://deb.debian.org/debian/$f"
  case $b in *.debian.tar.*) mkdir -p "/tmp/deb-$p" "$out/debian/$p"; tar -C "/tmp/deb-$p" -xf "/tmp/$b"; cp -r /tmp/deb-$p/debian/{copyright,control,rules,patches,watch} "$out/debian/$p/";; *) mkdir -p "$out/debian/$p"; tar -tf "/tmp/$b" | head -400 > "$out/debian/$p/$b.list";; esac; done < "$out/debian-sources.txt"
curl -sS -o /dev/null -w '%{http_code} snapshot HEAD\n' -I "https://snapshot.debian.org/archive/debian/20261229T000000Z/pool/main/f/foo2zjs/" | tee "$out/snapshot.txt"
# foomatic's PPDs
{ ls -la /usr/share/cups/model /usr/share/ppd; du -shL /usr/share/ppd/* /usr/share/cups/model/*; } > "$out/ppd-where.txt" 2>&1
pacman -Ql foomatic-db-ppds | head -40 >> "$out/ppd-where.txt"; pacman -Ql foomatic-db-nonfree-ppds | awk '{print $2}' > "$out/nonfree-files.txt"
mkdir /tmp/fold; cd /tmp/fold; pacman -Qlq foomatic-db-ppds foomatic-db-nonfree-ppds | grep -E '\.ppd(\.gz)?$' | while read -r f; do n=$(echo "${f#/usr/share/}" | tr / +); zcat -f "$f" > "/tmp/fold/${n%.gz}"; done
{ ls | wc -l; du -sb .; echo "tar.xz -9e:"; tar -c . | xz -9e -T0 --lzma2=dict=256MiB | wc -c; echo "zstd -19 long:"; tar -c . | zstd -19 --long=28 -T0 | wc -c; } > "$out/fold.txt" 2>&1
grep -hoaE '^\*cupsFilter2?:.*' -r . | awk '{print $NF}' | sort | uniq -c | sort -rn | head -60 > "$out/ppd-filters.txt"
grep -hoaE '^\*(1284DeviceID|NickName|ModelName|Product|Manufacturer|cupsFilter2?|FoomaticIDs|driverName|driverType|driverNonFree|hpPrinterLanguage):.*' -r . --with-filename > "$out/ppd-heads.txt"; xz -T0 "$out/ppd-heads.txt"
{ for f in $(pacman -Qlq hplip | grep -E '\.ppd(\.gz)?$'); do echo "## $f"; zcat -f "$f" | grep -aE '^\*(1284DeviceID|NickName|cupsFilter2?|hpPrinterLanguage|hpPrinterPlatform|cupsVersion|FileVersion|cupsModelNumber|DefaultPageSize):'; done; } > "$out/hp-heads.txt"; xz -T0 "$out/hp-heads.txt"
grep -rhoaE 'FoomaticRIPCommandLine: *"[^"&]*' . | sed 's/.*: *"//' | tr '|;' '\n\n' | awk '{print $1}' | sort | uniq -c | sort -rn | head -80 > "$out/foomatic-programs.txt"
# LBP6030's driver, Epson's older ones
UA='Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/120.0.0.0 Safari/537.36'
mkdir -p "$out/aur"; for p in cndrvcups-lt cnrdrvcups-sfp epson-inkjet-printer-201401w epson-inkjet-printer-201207w epson-inkjet-printer-escpr samsung-unified-driver pantum-driver xerox-phaser-3020 canon-lbp2900-capt; do git clone -q "https://aur.archlinux.org/$p.git" "/tmp/aur-$p" && { mkdir -p "$out/aur/$p"; cp /tmp/aur-$p/* "$out/aur/$p/" 2>/dev/null; }; done
git clone -q https://github.com/Truenomaxs/canon-ufrii-lt /tmp/lt; cp /tmp/lt/*.nix "$out/aur/"
git clone -q https://github.com/mounaiban/captdriver.wiki.git /tmp/captwiki; mkdir -p "$out/captwiki"; for f in /tmp/captwiki/*.md; do n=${f##*/}; cp "$f" "$out/captwiki/${n//[^A-Za-z0-9._-]/_}"; done
git clone -q https://github.com/mounaiban/captdriver /tmp/capt && { cp /tmp/capt/src/canon-lbp.drv "$out/"; git -C /tmp/capt log --oneline -30 > "$out/capt-log.txt"; git -C /tmp/capt branch -r >> "$out/capt-log.txt"; }
git clone -q https://github.com/OpenPrinting/splix /tmp/splix && { git -C /tmp/splix tag | tail -5; git -C /tmp/splix log --oneline -20; ls -R /tmp/splix/splix/ppd 2>/dev/null | head -80; } > "$out/splix.txt"
mkdir -p "$out/zj"; git clone -q https://github.com/RinWate/zj-58 /tmp/zj && cp -r /tmp/zj/* "$out/zj/"; git clone -q https://github.com/sv99/rastertokpsl-re /tmp/kpsl && { mkdir -p "$out/kpsl"; (cd /tmp/kpsl; find . -name '*.ppd*' -o -name '*.c' -o -name 'CMake*' -o -name 'Makefile' | xargs cp --parents -t "$out/kpsl"); }
git clone -q https://github.com/ondrej-zary/carps-cups /tmp/carps && cp /tmp/carps/*.drv "$out/"
git clone -q https://github.com/philpem/printer-driver-ptouch /tmp/pt && git -C /tmp/pt tag | tail -3 > "$out/ptouch.txt"
find "$out" -depth -name '*[:"<>|*?]*' -print -exec rm -rf {} +; chmod -R a+rX "$out"
