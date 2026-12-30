# A first look at the ways to run Mac apps.
note "memory before: $(used) MB; $(uname -r); $(id $U)"
N=https://objectstorage.eu-frankfurt-1.oraclecloud.com/n/frkl6trjljgg/b/darlinghq/o/nightly%2F20261229%2Fdarling-20261229-cca9d807b4
GH=https://github.com
get $N-SHA256SUMS - darling.sums; cat $F/darling.sums
get $N-macho.tar.xz - macho.tar.xz; get $N-host-x86_64.tar.xz - host.tar.xz
get $GH/HexFiend/HexFiend/releases/download/v2.18.1/Hex_Fiend_2.18.1.dmg - "Hex_Fiend.dmg"
get $GH/luanti-org/luanti/releases/download/5.18.1/luanti_5.18.1_macos12.3_x86_64.zip - luanti.zip
get https://get.videolan.org/vlc/3.0.24/macosx/vlc-3.0.24-intel64.dmg - vlc.dmg
get $GH/localsend/localsend/releases/download/v1.19.1/LocalSend-1.19.1.dmg - LocalSend.dmg
get $GH/chocolate-doom/chocolate-doom/releases/download/chocolate-doom-3.1.1/chocolate-doom-3.1.1-x86.dmg - chocolate-doom.dmg
get $GH/textmate/textmate/releases/download/v2.0.23/TextMate_2.0.23.tbz - TextMate.tbz
get $GH/IvanMathy/Boop/releases/download/1.4.0/Boop.zip - Boop.zip
get $GH/keepassxreboot/keepassxc/releases/download/2.8.0/KeePassXC-2.8.0-1-x86_64.dmg - KeePassXC.dmg
get $GH/BurntSushi/ripgrep/releases/download/16.0.0/ripgrep-16.0.0-x86_64-apple-darwin.tar.gz - ripgrep.tar.gz
get $GH/inigo99/scion/releases/download/v0.6.3/scion-0.6.3-x86_64.AppImage e41ab61e341a04b36f65c502264e0f2390a935d4a043b689e5095b8f33f8fa01 scion.AppImage

pacman -S --noconfirm --needed llvm21-libs fuse2 glu ocl-icd vulkan-swrast libxkbfile giflib p7zip > "$r/mac-pacman.log" 2>&1; tail -2 "$r/mac-pacman.log"
tar -tf $F/host.tar.xz > "$r/darling-host.txt"; tar -tf $F/macho.tar.xz > "$r/darling-macho.txt"
at=$(now); tar -xpf $F/macho.tar.xz -C / && tar -xpf $F/host.tar.xz -C /; note "Darling unpacked in $(since $at) s: $(du -sm /opt/darling | cut -f1) MB"
ls -la /opt/darling /opt/darling/bin; for f in WebKit SwiftUI Combine Metal; do ls -d /opt/darling/libexec/darling/System/Library/Frameworks/$f.framework 2>&1; done
find /opt/darling /usr/bin/darling* -type f -perm -100 -exec sh -c 'file -b "$1" | grep -q "ELF 64" && ldd "$1" 2>/dev/null | grep "not found" | sed "s|^|$1: |"' _ {} \; 2>/dev/null | sort | uniq > "$r/darling-missing.txt"; head -30 "$r/darling-missing.txt"
D=$(command -v darling || echo /opt/darling/bin/darling); ln -sf $D /usr/local/bin/darling
at=$(now); as timeout 300 darling shell uname -a > "$r/darling-first.log" 2>&1; note "first start: $? in $(since $at) s: $(tail -3 "$r/darling-first.log" | tr '\n' ' ')"
at=$(now); as timeout 60 darling shell sw_vers; note "second: $(since $at) s; memory $(used) MB; prefix $(du -sm $H/.darling | cut -f1) MB"
tar -xzf $F/ripgrep.tar.gz -C /tmp; cp /tmp/ripgrep*/rg $F/rg; as timeout 60 darling shell /Volumes/SystemRoot$F/rg --version
as timeout 60 darling shell ls /Applications "/System/Applications" > "$r/darling-apps.txt" 2>&1; cat "$r/darling-apps.txt"
shut() { as hyprctl -j clients | jq -r '.[] | select(.class | test("vault|quantum|hub"; "i") | not) | .address' | while read -r a; do as hyprctl eval "hl.dispatch(hl.dsp.window.close({ window = \"address:$a\" }))" >/dev/null; done; sleep 2; }
try() {  # name, seconds, command...: what appears
    local n=$1 s=$2 at; shift 2; at=$(now); LOG=d-$n start timeout 200 "$@"; appears "." $s; note "$n: a window after $SECS s; $(clients)"; sleep 20; photo $U "d-$n"; note "memory with $n: $(used) MB"; }
try textedit 90 darling open -a TextEdit; shut; try chess 60 darling open -a Chess; shut
as darling shell pkill -x TextEdit; as darling shell pkill -x Chess
for d in Hex_Fiend vlc LocalSend chocolate-doom KeePassXC; do
    at=$(now); as timeout 120 darling shell hdiutil attach "/Volumes/SystemRoot$F/$d.dmg" > "$r/attach-$d.log" 2>&1; tail -3 "$r/attach-$d.log"
    vol=$(grep -oE '/Volumes/.*' "$r/attach-$d.log" | tail -1); app=$(as darling shell sh -c "ls -d '$vol'/*.app" 2>/dev/null | head -1 | tr -d '\r'); note "$d: $vol, $app"
    as timeout 200 darling shell cp -R "$app" /Applications/; b=$(basename "$app" .app); note "copied $b in $(since $at) s"
    try "$d" 90 darling open -a "$b"; shut; as darling shell killall "$b" >/dev/null 2>&1
done
as sh -c "cd /tmp && rm -rf t && mkdir t && cd t && unzip -q $F/luanti.zip && ls"; as cp -r /tmp/t/*.app $H/.darling/Applications/ 2>/dev/null || as cp -r /tmp/t/luanti.app $H/.darling/Applications/
try luanti 90 darling open -a luanti; shut
as darling shutdown; sleep 3; note "Darling off: $(used) MB, $(pgrep -af darling | head -3)"
cp -r $H/.darling/private/var/log "$r/darling-log" 2>/dev/null

chmod +x $F/scion.AppImage; as mkdir -p /tmp/scion; as sh -c "cd /tmp/scion && $F/scion.AppImage --appimage-extract >/dev/null"; ls /tmp/scion/squashfs-root; S=/tmp/scion/squashfs-root/AppRun
as $S doctor 2>&1 | tail -30
as sh -c "cd /tmp && rm -rf t2 && mkdir t2 && cd t2 && tar -xjf $F/TextMate.tbz; unzip -q $F/Boop.zip; ls"
for a in "$F/Hex_Fiend.dmg" /tmp/t2/TextMate.app /tmp/t2/Boop.app "$F/vlc.dmg" "$F/LocalSend.dmg" "$F/chocolate-doom.dmg" /tmp/t/luanti.app "$F/KeePassXC.dmg"; do
    n=s-$(basename "${a%.*}"); LOG=$n start timeout 60 $S "$a"; appears "." 40; note "Scion $n: $SECS s; $(clients)"; sleep 15; photo $U "$n"; note "memory: $(used) MB"; shut; pkill -u $U -f squashfs-root; sleep 1
done
