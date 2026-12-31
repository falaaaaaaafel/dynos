# Mac apps, opened by two clicks on their files. Darling runs them; nothing of Apple is here.
GH=https://github.com
while read -r name sum address <&3; do [[ -z $name || $name == \#* ]] || get "$address" "$sum" "$name.${address##*.}"; done 3< /run/test/apps/mac-apps.txt
get $GH/BurntSushi/ripgrep/releases/download/16.0.0/ripgrep-16.0.0-x86_64-apple-darwin.tar.gz aa9183b0e0bfac03c5818895ad18b75001c402d230063898abfe5a58cd413caa ripgrep.tar.gz
get $GH/ip7z/7zip/releases/download/26.07/7z2607-mac.tar.xz - 7z-mac.tar.xz
pacman -S --noconfirm --needed 7zip fuse2 glu ocl-icd libxkbfile giflib vulkan-swrast gdb llvm > "$r/mac-pacman.log" 2>&1 || tail -5 "$r/mac-pacman.log"
update-mime-database /usr/share/mime; update-desktop-database -q /usr/share/applications; mkdir -p /tmp/cores; chmod 1777 /tmp/cores; sysctl -qw kernel.core_pattern=/tmp/cores/core.%p.%e
as mkdir -p "$F/cli"; as tar -xzf "$F/ripgrep.tar.gz" -C "$F/cli" --strip-components=1; as tar -xJf "$F/7z-mac.tar.xz" -C "$F/cli"
E=$H/.local/share/applications; M=$H/.local/share/dynos/mac; here() { pgrep -u $U -fc 'darlingserver|mldr|launchd' || true; }
D() { as env DARLING_ROOTLESS=1 DPREFIX="$M/prefix" LD_LIBRARY_PATH="$M/libraries" timeout "${T:-60}" "$M/darling/bin/darling" "$@" < /dev/null; }
keep() { cp "$H/.local/state/dynos/mac.log" "$r/mac.log" 2>/dev/null; tail -c 200000 "$M/prefix/private/var/log/dserver.log" > "$r/dserver.log" 2>/dev/null; }
OTHERS='^(org.dynos.Vault|dynos-mac|dynos-app|org.quickshell|xdg-desktop-portal-gtk)$'
any() {  # seconds: a window that is none of ours; CLASS and SECS
    local from; from=$(now); while :; do CLASS=$(as hyprctl -j clients | jq -r --arg o "$OTHERS" '[.[].class | select(test($o) | not)][0] // empty'); [[ $CLASS ]] && break; (( $(date +%s) - ${from%.*} > $1 )) && { SECS=never; return 1; }; sleep 0.1; done; SECS=$(since "$from"); }
printf '| App | Opened from its file | Seconds | Window or cause |\n|---|---|---|---|\n' > "$r/table.md"; opened=0
# One app: from two clicks on its file to its window, and what stopped it when there is none. It counts when a window is still there
# after ten seconds. Without a screen that answers nothing is true, and the test ends.
open_mac() {  # name in mac-apps.txt, seconds
    local n=$1 f line w cause= at0; f=$(ls "$F/$n".* | head -1); as hyprctl -j clients >/dev/null && as grim /tmp/alive.png || { say "the screen is alive before $n" false; exit; }
    line=$(wc -c < "$H/.local/state/dynos/mac.log" 2>/dev/null || echo 0); rm -f /tmp/cores/*
    if [[ $f != *.dmg ]]; then as mkdir -p "$F/$n"; as bsdtar -xf "$f" -C "$F/$n"; f=$(find "$F/$n" -maxdepth 2 -name '*.app' | head -1); fi
    twice "$f"; [[ $f == *.app ]] || agree '^dynos-mac$' 60 "m-$n-add"; at0=$(now)
    if [[ ! -e $M/prefix/private ]]; then agree '^dynos-mac$' 60 m-first-time; sleep 5; photo $U m-fetching; for _ in {1..300}; do as hyprctl -j clients | jq -e 'any(.[]; .class == "dynos-mac")' >/dev/null || break; sleep 1; done; note "Darling set up in $(since "$at0") s, $(du -sm "$M" | cut -f1) MB"; fi
    any "${2:-60}"; sleep "${WAIT:-10}"; photo $U "m-$n"; w=$(as hyprctl -j clients | jq -r --arg o "$OTHERS" '[.[] | select(.class | test($o) | not) | "\(.title) \(.size[0])×\(.size[1])"] | join(", ")'); [[ $w ]] || SECS="never"
    { tail -c +$((line + 1)) "$H/.local/state/dynos/mac.log"; for c in /tmp/cores/core.*; do [[ -f $c ]] && { timeout 90 gdb -q -batch -c "$c" -x /run/test/apps/mac-stack.py 2>&1; break; }; done; } > "$r/mac-$n.log"
    if [[ $SECS == never ]]; then
        [[ -s $r/mac-$n.log ]] && ! pgrep -u $U -f 'Contents/MacOS/' >/dev/null || for p in $(pgrep -u $U -f 'Contents/MacOS/' | head -3); do [[ $(readlink "/proc/$p/exe") == *mldr* ]] && timeout 90 gdb -q -batch -p "$p" -x /run/test/apps/mac-stack.py >> "$r/mac-$n.log" 2>&1; done
        cause=$(python3 -I /run/test/apps/mac-cause.py "$r/mac-$n.log"); echo "FAILED $n opens from its file: $cause"
    else opened=$((opened+1)); echo "OK     $n opens from its file"; fi
    echo "| $n | $([[ $SECS == never ]] && echo no || echo yes) | $SECS | ${w:-${cause//|//}} |" >> "$r/table.md"; note "$n: $SECS s, $(used) MB, Darling's processes: $(here), $(weight 'darling|mldr|launchd|MacOS') MB; $w"; keep; [[ $SECS != never ]]
}
done_() { shut .; sleep 3; for _ in {1..10}; do [[ $(here) == 0 ]] && break; sleep 1; done; [[ $(here) == 0 ]] || { note "still there: $(pgrep -u $U -af 'MacOS|darling' | cut -c1-120 | head -4 | tr '\n' ';')"; as dynos-app stop mac; sleep 2; }; }
[[ ! -d /run/test/files/more ]] || { mkdir -p /usr/share/dynos/mac; cp -r /run/test/files/more/. /usr/share/dynos/mac/; }; note "packages/mac: $(ls /usr/share/dynos/mac 2>/dev/null | tr '\n' ' ')"
brought; note "before: $(used) MB; Darling's processes: $(here)"

# 1. The apps, one after the other, the first with the question and the download
open_mac localsend; done_; open_mac vlc; done_; open_mac luanti; done_; open_mac cmake; done_; open_mac textmate; done_; open_mac obs; done_; open_mac rustdesk; done_; open_mac keepassxc; done_; open_mac hexfiend; done_
say "real Mac apps open from their files ($opened of them)" test "$opened" -gt 0; cat "$r/table.md"

# 2. Programs without a window, and as fast as Linux? The same work by the same program
D exec "$F/cli/rg" --version | head -2; (cd /usr/share && for _ in 1 2 3; do at=$(now); rg -c the /usr/share/licenses > /dev/null; note "ripgrep of Linux: $(since $at) s"; at=$(now); D exec "$F/cli/rg" -c the /Volumes/SystemRoot/usr/share/licenses > /dev/null; note "ripgrep of macOS: $(since $at) s"; done)
for _ in 1 2 3; do note "Linux: $(7z b 2 -mmt4 -md25 | grep -E '^Tot|^Avr' | tr '\n' ' ')"; note "Mac:   $(T=200 D exec "$F/cli/7zz" b 2 -mmt4 -md25 2>&1 | grep -E '^Tot|^Avr' | tr -d '\r' | tr '\n' ' ')"; done; as dynos-app stop mac

# 3. From the launcher, how fast, and what stays when all is closed
as dynos-app list; hex=$(as dynos-app list --json | jq -r '.[] | select(.name | test("Hex")) | .id'); speed "Hex Fiend (Mac)" 'Hex Fiend' "$hex"; speed "Text Editor (Linux)" 'TextEditor' org.gnome.TextEditor
shut .; PAUSE=0.4 key meta_l-spc; sleep 2; typed "hex"; sleep 2; photo $U m-80-spotlight; press esc; start dynos-app show mac; sleep 4; photo $U m-81-show; press esc
start dynos-app remove "$hex"; sleep 4; photo $U m-82-remove; press ret; sleep 6; say "Hex Fiend is gone, with its entry" bash -c "[[ ! -e '$H/Applications/Hex Fiend.app' && ! -e $E/$hex.desktop ]]"
as dynos-app status --json; shut .; sleep 10; note "all closed: $(used) MB, Darling's processes: $(here)"; say "nothing of the Mac apps stays in the memory" test "$(here)" = 0; du -sm "$M" "$M"/*; keep
