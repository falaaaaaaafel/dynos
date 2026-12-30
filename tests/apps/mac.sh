# Mac apps, opened by two clicks on their files. Darling runs them; nothing of Apple is here.
GH=https://github.com
get $GH/HexFiend/HexFiend/releases/download/v2.18.1/Hex_Fiend_2.18.1.dmg 837041623a21eaae59b9b6c0bb7f75533938ab96580861ee7e276bb926e0e076 Hex_Fiend_2.18.1.dmg
get $GH/transmission/transmission/releases/download/4.1.5/Transmission-4.1.5.dmg 84c012b4660c33a1b511f7e8cfce45192e7131f399ff4744de348ad922e50782 Transmission-4.1.5.dmg
get $GH/macvim-dev/macvim/releases/download/release-184/MacVim_10.9.dmg 02b70576fd6beb65267bd60856dee84692ca3a97e0d3c9d62af823673cd44240 MacVim.dmg
get https://get.videolan.org/vlc/3.0.24/macosx/vlc-3.0.24-intel64.dmg 1ef6c903e2dc026d4e58ddf7b2a9ed0eb6f8caf80a9a9f46f96490340b962707 vlc-3.0.24-intel64.dmg
get $GH/localsend/localsend/releases/download/v1.19.1/LocalSend-1.19.1.dmg 92e70bef9a521623de8e2575fe2f2092e72e72fa7c5482b8b4db3ce6a6649b8c LocalSend-1.19.1.dmg
get $GH/chocolate-doom/chocolate-doom/releases/download/chocolate-doom-3.1.1/chocolate-doom-3.1.1-x86.dmg 483d926b0eb9adb2872218c16318ca0f62ab3a47c85f178f5168137d6afd4777 chocolate-doom-3.1.1-x86.dmg
get $GH/keepassxreboot/keepassxc/releases/download/2.8.0/KeePassXC-2.8.0-1-x86_64.dmg 28492c5535570020179150b2871b3c54abd032cbb8cdee2f1b3fa7c46cdba43e KeePassXC-2.8.0-1-x86_64.dmg
get $GH/sqlitebrowser/sqlitebrowser/releases/download/v3.13.1/DB.Browser.for.SQLite-v3.13.1.dmg - DB.Browser.for.SQLite.dmg
get $GH/stella-emu/stella/releases/download/7.0/Stella-7.0-macos.dmg - Stella-7.0-macos.dmg
get $GH/pencil2d/pencil/releases/download/v0.7.2/pencil2d-mac-v0.7.2.dmg 9d65cb23326c0b0bc9f86995e70c74d6745212c61d8f535fd340866854f64fe0 pencil2d.dmg
get $GH/HandBrake/HandBrake/releases/download/1.12.0/HandBrake-1.12.0.dmg 8d3de56b9a72146bb1804e53af56a97816509f98f478a520e8ea15499ed31309 HandBrake-1.12.0.dmg
get $GH/luanti-org/luanti/releases/download/5.18.1/luanti_5.18.1_macos12.3_x86_64.zip f27d22eb62971e3678e7aa114b8bde799e064e4b8fd39d1634ccdc7032197292 luanti.zip
get $GH/IvanMathy/Boop/releases/download/1.4.0/Boop.zip 8c4492baf6d5b1d26d157877f53d063259e615d784e8ab4d046d3ee67fb9b345 Boop.zip
get $GH/sveinbjornt/Platypus/releases/download/v5.5.0/platypus5.5.0.zip 2fad132e717e6543b41e5e7aeb357e8846baf8c9f3b3cb2919dc0f5eec3de415 Platypus.zip
get $GH/sveinbjornt/Sloth/releases/download/3.6/sloth-3.6.zip d3997c364c0b5f58e8676d336b78943cfcbc54e6c78cab348bd1580c29332da6 Sloth.zip
get $GH/MacPass/MacPass/releases/download/0.8.2/MacPass-0.8.2.zip 1e130f5322329ee75ed39c921ed4ea366101cd4bfb5c495d15735db90b961a73 MacPass.zip
get $GH/MacDownApp/macdown/releases/download/v0.7.3/MacDown.app.zip - MacDown.zip
get $GH/textmate/textmate/releases/download/v2.0.23/TextMate_2.0.23.tbz f8dba933209bd01070028892474bf0b72f36c673f7bcb8da5973f93ddc387420 TextMate.tbz
get $GH/BurntSushi/ripgrep/releases/download/16.0.0/ripgrep-16.0.0-x86_64-apple-darwin.tar.gz aa9183b0e0bfac03c5818895ad18b75001c402d230063898abfe5a58cd413caa ripgrep.tar.gz
get $GH/ip7z/7zip/releases/download/26.07/7z2607-mac.tar.xz - 7z-mac.tar.xz
pacman -S --noconfirm --needed 7zip fuse2 glu ocl-icd libxkbfile giflib vulkan-swrast perl-file-mimeinfo > "$r/mac-pacman.log" 2>&1 || tail -5 "$r/mac-pacman.log"
update-mime-database /usr/share/mime; update-desktop-database -q /usr/share/applications
for z in luanti Boop Platypus Sloth MacPass MacDown; do as mkdir -p "$F/$z" && as bsdtar -xf "$F/$z.zip" -C "$F/$z"; done; as mkdir -p "$F/TextMate"; as tar -xjf "$F/TextMate.tbz" -C "$F/TextMate"; as mkdir -p "$F/cli"; as tar -xzf "$F/ripgrep.tar.gz" -C "$F/cli" --strip-components=1; as tar -xJf "$F/7z-mac.tar.xz" -C "$F/cli"
for f in Hex_Fiend_2.18.1.dmg vlc-3.0.24-intel64.dmg; do note "$f is $(as xdg-mime query filetype "$F/$f"), opened by $(as xdg-mime query default "$(as xdg-mime query filetype "$F/$f")")"; done
E=$H/.local/share/applications; M=$H/.local/share/dynos/mac; here() { pgrep -u $U -fc 'darling|mldr|launchd' || true; }
D() { as env DARLING_ROOTLESS=1 DPREFIX="$M/prefix" timeout "${T:-60}" "$M/darling/bin/darling" "$@" < /dev/null; }
keep() { cp "$H/.local/state/dynos/mac.log" "$r/mac.log" 2>/dev/null; tail -c 200000 "$M/prefix/private/var/log/dserver.log" > "$r/dserver.log" 2>/dev/null; }
OTHERS='^(org.dynos.Vault|dynos-mac|dynos-app|org.quickshell|xdg-desktop-portal-gtk)$'
any() {  # seconds: a window that is none of ours; CLASS and SECS
    local from; from=$(now); while :; do CLASS=$(as hyprctl -j clients | jq -r --arg o "$OTHERS" '[.[].class | select(test($o) | not)][0] // empty'); [[ $CLASS ]] && break; (( $(date +%s) - ${from%.*} > $1 )) && { SECS=never; return 1; }; sleep 0.1; done; SECS=$(since "$from"); }
note "before: $(used) MB; Darling's processes: $(here)"

# 1. The first Mac file of all: the question, the download, the app, one thing done in it
SHOW=m-00-vault twice "$F/Hex_Fiend_2.18.1.dmg"; agree '^dynos-mac$' 40 m-01-add; at=$(now); sleep 4; agree '^dynos-mac$' 30 m-02-first-time; sleep 12; photo $U m-03-fetching
for _ in {1..600}; do as hyprctl -j clients | jq -e 'any(.[]; .class == "dynos-mac")' >/dev/null || break; sleep 1; done; note "Darling fetched and set up in $(since $at) s, $(du -sm "$M" | cut -f1) MB"; keep
D status --json > "$r/darling-status.json" 2>&1; D shell sw_vers
any 90; note "Hex Fiend: a window ($CLASS) $SECS s later"; sleep 8; photo $U m-04-hexfiend; note "$(clients)"; note "with it: $(used) MB, Darling's processes: $(here), $(weight 'darling|mldr|launchd|MacOS') MB"; pgrep -u $U -af 'darling|mldr|MacOS' | cut -c1-220 > "$r/mac-processes.txt"
desk state > "$r/mac-island.json"; note "the island shows: $(jq -c '.menus // .bar // .open' "$r/mac-island.json" 2>/dev/null | head -c 400)"
typed "4461726c696e67"; sleep 1; photo $U m-05-hexfiend-typed; press meta_l-s; sleep 4; photo $U m-06-hexfiend-save; press meta_l-a; typed "force.bin"; press ret; sleep 4; photo $U m-07-hexfiend-saved; find "$H" -name 'force.bin' -newer "$r/started" 2>/dev/null; shut .; sleep 4
note "closed: $(used) MB, Darling's processes: $(here)"

# 2. One after the other: does a window come, what is in it
open_mac() {  # file, name, seconds
    twice "$1" || return; local n=$2 at; at=$(now); if [[ $1 != *.app ]]; then agree '^dynos-mac$' 60 "m-$n-add"; fi; any "${3:-60}"; note "$n: a window ($CLASS) after $SECS s"; sleep "${WAIT:-12}"; photo $U "m-$n"
    [[ $SECS == never || $(clients) == *"\"class\":\"$CLASS\""* ]] || { note "$n: its window is gone again"; SECS=never; }
    say "$n opens from its file" test "$SECS" != never; note "$n: $(used) MB, $(clients)"; keep
    [[ $SECS == never ]] && { p=$(as sh -c "grep -l '^X-dynOS-Kind=mac' $E/*.desktop | xargs ls -t | head -1 | xargs sed -n 's/^X-dynOS-File=//p'"); LOST+=("$(basename "$p" .app | tr ' ' '_')"); T=25 D exec "$(ls -d "$p"/Contents/MacOS/* | head -1)" > "$r/direct-$n.log" 2>&1; note "$n by hand ended with $?: $(tail -2 "$r/direct-$n.log" | tr '\n' ' ' | cut -c1-300)"; }
}
done_() { shut .; sleep 3; for _ in {1..10}; do [[ $(here) == 0 ]] && break; sleep 1; done; [[ $(here) == 0 ]] || { note "still there: $(pgrep -u $U -af 'MacOS|darling' | cut -c1-120 | head -4 | tr '\n' ';')"; as dynos-app stop mac; sleep 2; }; }
open_mac "$F/TextMate/TextMate.app" textmate; typed "Force equals mass times acceleration."; sleep 1; photo $U m-textmate-typed; press meta_l-s; sleep 3; photo $U m-textmate-save; done_
open_mac "$F/Transmission-4.1.5.dmg" transmission; done_
open_mac "$F/MacVim.dmg" macvim; typed "iEnergy equals mass"; photo $U m-macvim-typed; done_
open_mac "$F/Platypus/Platypus.app" platypus; done_
open_mac "$(ls -d "$F"/Sloth/*.app)" sloth; done_
open_mac "$(ls -d "$F"/MacPass/*.app)" macpass; done_
open_mac "$(ls -d "$F"/MacDown/*.app)" macdown; typed "# Newton"; sleep 1; photo $U m-macdown-typed; done_
open_mac "$(ls -d "$F"/Boop/*.app)" boop; done_
WAIT=20 open_mac "$F/vlc-3.0.24-intel64.dmg" vlc; done_
WAIT=20 open_mac "$F/LocalSend-1.19.1.dmg" localsend; done_
open_mac "$F/chocolate-doom-3.1.1-x86.dmg" doom; done_
WAIT=20 open_mac "$F/KeePassXC-2.8.0-1-x86_64.dmg" keepassxc 90; done_
open_mac "$F/DB.Browser.for.SQLite.dmg" sqlite; done_
open_mac "$F/Stella-7.0-macos.dmg" stella; done_
open_mac "$F/pencil2d.dmg" pencil; done_
open_mac "$F/HandBrake-1.12.0.dmg" handbrake; done_
WAIT=25 open_mac "$(ls -d "$F"/luanti/*.app)" luanti; done_

# What Darling could not: does Scion, which is younger and made in another way?
get $GH/inigo99/scion/releases/download/v0.6.3/scion-0.6.3-x86_64.AppImage e41ab61e341a04b36f65c502264e0f2390a935d4a043b689e5095b8f33f8fa01 scion; chmod 755 "$F/scion"
for f in "$H"/Applications/*.app; do
    n=$(basename "$f" .app); [[ " ${LOST[*]:-} " == *" $(echo "$n" | tr ' ' '_') "* || $n =~ ^(Hex|Boop) ]] || continue
    LOG=scion start env APPIMAGE_EXTRACT_AND_RUN=1 timeout 60 "$F/scion" "$f"; any 40; note "Scion, $n: a window ($CLASS) after $SECS s"; sleep 8; photo $U "m-scion-${n// /-}"; note "$(clients)"; shut .; pkill -u $U -f "$F/scion"; sleep 2
done

# 3. Programs without a window, and as fast as Linux? The same work by the same program
D exec "$F/cli/rg" --version | head -2; (cd /usr/share && for _ in 1 2 3; do at=$(now); rg -c the /usr/share/licenses > /dev/null; note "ripgrep of Linux: $(since $at) s"; at=$(now); D exec "$F/cli/rg" -c the /Volumes/SystemRoot/usr/share/licenses > /dev/null; note "ripgrep of macOS: $(since $at) s"; done)
for _ in 1 2 3; do note "Linux: $(7z b 2 -mmt4 -md25 | grep -E '^Tot|^Avr' | tr '\n' ' ')"; note "Mac:   $(T=200 D exec "$F/cli/7zz" b 2 -mmt4 -md25 2>&1 | grep -E '^Tot|^Avr' | tr -d '\r' | tr '\n' ' ')"; done; as dynos-app stop mac

# 4. From the launcher, how fast, and what stays when all is closed
as dynos-app list; hex=$(as dynos-app list --json | jq -r '.[] | select(.name | test("Hex")) | .id'); speed "Hex Fiend (Mac)" 'Hex Fiend' "$hex"; speed "Text Editor (Linux)" 'TextEditor' org.gnome.TextEditor
shut .; PAUSE=0.4 key meta_l-spc; sleep 2; typed "hex"; sleep 2; photo $U m-80-spotlight; press esc; start dynos-app show mac; sleep 4; photo $U m-81-show; press esc
start dynos-app remove "$hex"; sleep 4; photo $U m-82-remove; press ret; sleep 6; say "Hex Fiend is gone, with its entry" bash -c "[[ ! -e '$H/Applications/Hex Fiend.app' && ! -e $E/$hex.desktop ]]"
as dynos-app status --json; shut .; sleep 10; note "all closed: $(used) MB, Darling's processes: $(here)"; say "nothing of the Mac apps stays in the memory" test "$(here)" = 0; du -sm "$M" "$M"/*; keep
