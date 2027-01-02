#!/usr/bin/env bash
# Checks without building the ISO: syntax, disk rules, configuration, and package availability.
# Needs: bash, curl, jq, ruby, python3. Runs on macOS and Linux in less than a minute.
set -u
cd -- "$(dirname -- "$0")/.." || exit 1
t=$(mktemp -d); trap 'rm -rf "${t:?}"' EXIT
failed=0; fail() { echo "FAILED $*"; failed=$((failed+1)); }; ok() { echo "OK     $*"; }
fetch() {  # The GitHub API limits anonymous requests, so the Actions token is used if there is one, only for that address
    local h=(); [[ $1 == https://api.github.com/* && -n ${GH_TOKEN:-} ]] && h=(-H "Authorization: Bearer $GH_TOKEN")
    curl -fsSL --retry 2 -m 45 -A curl ${h[@]+"${h[@]}"} "$1"
}

# 1. Syntax and disk rules
n=0; while read -r f; do bash -n "$f" && n=$((n+1)) || fail "syntax $f"; done \
    < <(grep -rlE '^#!.*bash$' build tests profile mac; ls packages/*/PKGBUILD tests/qemu/*.sh tests/apps/*.sh); ok "$n bash scripts have valid syntax"
n=0; while read -r f; do python3 -c 'import ast,sys; ast.parse(open(sys.argv[1],encoding="utf-8").read())' "$f" && n=$((n+1)) || fail "syntax $f"; done \
    < <(grep -rlE '^#!.*python3$' profile; ls tests/test_space.py profile/airootfs/usr/local/lib/dynos/elsewhere/*.py); ok "$n Python scripts have valid syntax"
if command -v ruby >/dev/null; then ruby -ryaml -e 'ARGV.each { |f| YAML.load(File.read(f)) or exit 1 }' .github/workflows/*.yml && ok "YAML is valid" || fail "YAML"; else echo "NOT TESTED: YAML, there is no ruby"; fi
jq -e . profile/airootfs/etc/firefox/policies/policies.json >/dev/null && ok "JSON is valid" || fail "JSON"
# A new file below etc reaches installed systems only when build/system-package.sh names it; the rest is named here, because it is the image's or the computer's own.
mine='^(group|gshadow|hostname|locale\.conf|locale\.gen|nsswitch\.conf|passwd|shadow|vconsole\.conf|mkinitcpio\.conf\.d/archiso\.conf|mpv/mpv\.conf|pacman\.d/.*|plymouth/plymouthd\.conf|sddm\.conf\.d/99-dynos-live\.conf|sudoers\.d/.*|systemd/system-preset/.*|systemd/(system|user)/.*)$'
eval "$(sed -n '/^own=(/,/)$/p' build/system-package.sh)"
lost=$(comm -23 <(cd profile/airootfs/etc && find . -type f | sed 's#^\./##' | grep -vE "$mine" | sort) <(printf '%s\n' "${own[@]}" | sort) | tr '\n' ' '); [[ -z $lost ]] && ok "every setting below etc is in the package or known to stay out" || fail "in no package: $lost"
python3 -B tests/test_space.py >"$t/space" 2>&1 && ok "disk rules: $(grep -oE 'Ran [0-9]+' "$t/space" | cut -d' ' -f2) tests passed" || { fail "disk rules"; cat "$t/space"; }
python3 -B tests/name_apps_test.py >"$t/names" 2>&1 && python3 -B tests/alarms_test.py >>"$t/names" 2>&1 && python3 -B tests/label_keys_test.py >>"$t/names" 2>&1 && python3 -B tests/electron_bars_test.py >>"$t/names" 2>&1 && ok "app names, pictures, alarms and keys" || { fail "app names"; cat "$t/names"; }
python3 -B tests/apps/gtk_css_test.py >"$t/gtk" 2>&1 && ok "styles for apps of GTK: $(grep -c ^OK "$t/gtk") files read$(grep "^NOT TESTED" "$t/gtk" | sed 's/^/; /' | tr -d '\n')" || { fail "styles for apps of GTK"; grep -v "^OK" "$t/gtk"; }
python3 -B tests/shape_icon_test.py >"$t/shape" 2>&1 && ok "one shape for every icon: $(grep -c ^OK "$t/shape") tests passed$(grep "^NOT TESTED" "$t/shape" | sed 's/^/; /' | tr -d '\n')" || { fail "the shape of icons"; grep -v "^OK" "$t/shape"; }
python3 -B tests/own_icon_test.py >"$t/own" 2>&1 && ok "own icons: $(grep -c ^OK "$t/own") tests passed" || { fail "own icons"; grep -v "^OK" "$t/own"; }
python3 -B tests/keys_test.py >"$t/keys" 2>&1 && ok "names of keys: $(grep -c ^OK "$t/keys") tests passed$(grep "^NOT TESTED" "$t/keys" | sed 's/^/; /' | tr -d '\n')" || { fail "names of keys"; grep -v "^OK" "$t/keys"; }
python3 -B tests/crafts/words_test.py >"$t/words" 2>&1 && ok "texts and keys of the office apps: $(grep -oE 'Ran [0-9]+' "$t/words" | cut -d' ' -f2) tests passed" || { fail "texts and keys of the office apps"; cat "$t/words"; }
# The finger and the password at once: only our own line changes, once, and only where the module is.
for f in ours theirs; do printf '#%%PAM-1.0\nauth sufficient pam_fprintd.so max-tries=%s timeout=10\nauth include system-auth\n' "$([[ $f == ours ]] && echo 2 || echo 5)" >"$t/$f"; cp "$t/$f" "$t/$f.old"; done
turn() { sh profile/airootfs/usr/local/lib/dynos/touch-permission "$1" "$2"; }
turn "$t/ours" /nowhere && cmp -s "$t/ours" "$t/ours.old" && turn "$t/ours" /bin/sh && cp "$t/ours" "$t/once" && turn "$t/ours" /bin/sh && cmp -s "$t/ours" "$t/once" && turn "$t/theirs" /bin/sh && cmp -s "$t/theirs" "$t/theirs.old" \
    && [[ $(grep -v '^#' "$t/ours" | head -1) == -auth*sufficient*pam_dynos_touch.so && $(tail -1 "$t/ours") == 'auth include system-auth' ]] && grep -q '^#.*pam_fprintd\.so' "$t/ours" && ok "Touch ID for permissions" || fail "Touch ID for permissions"
r=$(command -v qmltestrunner6 qmltestrunner /usr/lib/qt6/bin/qmltestrunner | head -1)
QT_QPA_PLATFORM=offscreen "$r" -input tests/apps/kit >"$t/kit" 2>&1 && ok "what the apps share: a sheet keeps every click" || { fail "what the apps share"; cat "$t/kit"; }
python3 -B tests/power_limit_test.py >"$t/power" 2>&1 && ok "power limit" || { fail "power limit"; cat "$t/power"; }
bash tests/all_cores_test.sh >"$t/cores" 2>&1 && ok "all cores after sleep" || { fail "all cores after sleep"; cat "$t/cores"; }
bash tests/compile_shell_test.sh >"$t/compiled" 2>&1 && ok "the shell is compiled before it starts" || { fail "the shell is compiled before it starts"; cat "$t/compiled"; }
bash tests/efi_when_used_test.sh >"$t/efi" 2>&1 && ok "the EFI partition waits until somebody needs it" || { fail "the EFI partition"; cat "$t/efi"; }
bash tests/sleep_test.sh >"$t/sleep" 2>&1 && ok "sleep holds, and what has to run may run" || { fail "sleep holds, and what has to run may run"; cat "$t/sleep"; }
bash tests/wifi_driver_test.sh >"$t/driver" 2>&1 && ok "the driver of Wi-Fi, and the way back" || { fail "the driver of Wi-Fi, and the way back"; cat "$t/driver"; }
bash tests/bluetooth_start_test.sh >"$t/bluetooth" 2>&1 && ok "Bluetooth is asked again" || { fail "Bluetooth is asked again"; cat "$t/bluetooth"; }
python3 -B tests/settings_helper_test.py >"$t/helper" 2>&1 && ok "Touch ID and keyboard light, the parts outside the shell: $(grep -c ^OK "$t/helper") tests passed" || { fail "Touch ID and keyboard light"; grep -v "^OK" "$t/helper"; }
python3 -B tests/firewall_test.py >"$t/firewall" 2>&1 && ok "the firewall: $(grep -c ^OK "$t/firewall") tests passed$(grep "^NOT TESTED" "$t/firewall" | sed 's/^/; /' | tr -d '\n')" || { fail "the firewall"; grep -v "^OK" "$t/firewall"; }
python3 -B tests/usb_lock_test.py >"$t/usb" 2>&1 && ok "USB while the screen is locked: $(grep -c ^OK "$t/usb") tests passed$(grep "^NOT TESTED" "$t/usb" | sed 's/^/; /' | tr -d '\n')" || { fail "USB while the screen is locked"; grep -v "^OK" "$t/usb"; }
python3 -B tests/signing_test.py >"$t/signing" 2>&1 && ok "signed updates: $(grep -c ^OK "$t/signing") tests passed$(grep "^NOT TESTED" "$t/signing" | sed 's/^/; /' | tr -d '\n')" || { fail "signed updates"; grep -v "^OK" "$t/signing"; }
python3 -B tests/stable_test.py >"$t/stable" 2>&1 && ok "how stable it is: $(grep -c ^OK "$t/stable") tests passed" || { fail "how stable it is"; grep -v "^OK" "$t/stable"; }
python3 -B tests/wifi_address_test.py >"$t/wifi" 2>&1 && ok "a Wi-Fi address for each network: $(grep -c ^OK "$t/wifi") tests passed$(grep "^NOT TESTED" "$t/wifi" | sed 's/^/; /' | tr -d '\n')" || { fail "a Wi-Fi address for each network"; grep -v "^OK" "$t/wifi"; }
python3 -B tests/sandbox_test.py >"$t/sandbox" 2>&1 && ok "what services may do: $(grep -c ^OK "$t/sandbox") tests passed$(grep "^NOT TESTED" "$t/sandbox" | sed 's/^/; /' | tr -d '\n')" || { fail "what services may do"; grep -v "^OK" "$t/sandbox"; }
python3 -B tests/elsewhere_test.py >"$t/elsewhere" 2>&1 && ok "apps from elsewhere: $(grep -c ^OK "$t/elsewhere") tests passed" || { fail "apps from elsewhere"; grep -v "^OK" "$t/elsewhere"; }
# Two computers that send to each other over good and bad links take some minutes: beside the rest too, and only where the program is.
localsend=; command -v dynos-localsend >/dev/null || [[ -n ${DYNOS_LOCALSEND:-} ]] && { { python3 -B tests/localsend_test.py >"$t/localsend" 2>&1; echo $? >"$t/localsend.end"; } & localsend=$!; }
# The place waits for services that do not answer, more than a minute in all: it runs next to the rest, and is asked at the end.
if [[ $(uname) == Linux ]] && command -v gnome-keyring-daemon dbus-run-session >/dev/null && python3 -c 'import gi; gi.require_version("Secret", "1")' 2>/dev/null; then
    { python3 -B tests/place_test.py >"$t/place" 2>&1; echo $? >"$t/place.end"; } & place=$!; fi
python3 -B tests/update_test.py >"$t/update" 2>&1 && ok "updates, and taking them back: $(grep -c ^OK "$t/update") tests passed" || { fail "updates"; grep -v "^OK" "$t/update"; }
[[ $(uname) != Linux ]] || { python3 -B tests/session_test.py >"$t/session" 2>&1 && ok "log in: $(grep -c ^OK "$t/session") tests passed" || { fail "log in"; cat "$t/session"; }; }

# 2. Repo data, fetched in parallel
R=https://geo.mirror.pkgbuild.com
api() { if [[ -n ${GH:-} ]]; then "$GH" api "$1"; else fetch "https://api.github.com/$1"; fi; } # GH: the GitHub CLI, for more than 60 questions an hour
for x in core extra multilib; do ( fetch "$R/$x/os/x86_64/$x.db" | tar -tzf - | sed -n 's#/$##p' > "$t/$x" ) & done
( api "repos/kaiT2en/KaiT2en-Arch/git/trees/gh-pages?recursive=1" | jq -r '.tree[].path' | sed -nE 's#^x86_64/(.*)-(x86_64|any)\.pkg\.tar\.zst$#\1#p' > "$t/kait2en" ) &
( api repos/NoaHimesaka1873/arch-mact2-mirror/releases/tags/release | jq -r '.assets[].name' | sed -nE 's#-(x86_64|any)\.pkg\.tar\.zst$##p' > "$t/mact2" ) &
c=$(sed -n 's/^ARCHISO_T2=//p' build/build-iso.sh); v=$(sed -n 's/^DYNOSHELL=//p' build/build-iso.sh)
( fetch "https://raw.githubusercontent.com/t2linux/archiso-t2/$c/archiso/grub/grub.cfg" > "$t/grub" ) &
( fetch "https://raw.githubusercontent.com/falaaaaaaafel/dynoshell/$v/scripts/install.sh" > "$t/ds" ) &
( fetch "https://raw.githubusercontent.com/falaaaaaaafel/dynoshell/$v/components/data/ConfigSchema.js" > "$t/schema" ) &
# Sources of the local packages: only make sure that the addresses exist.
for f in packages/*/PKGBUILD; do ( bash -c '. "$1"; for s in "${source[@]}"; do s=${s##*::}; case $s in git+*) u=${s#git+}; b=${u%%#*}; echo "${b%.git}/commit/${u##*commit=}";; *) echo "$s";; esac; done' _ "$f" |
    while read -r u; do if [[ $u != *://* ]]; then [[ -f $(dirname "$f")/$u ]] && echo "found $u" || echo "MISSING $f: $u"; continue; fi; curl -sfIL -m 30 -A curl -o /dev/null "$u" && echo "found $u" || echo "MISSING $u"; done > "$t/src-$(basename "$(dirname "$f")")" ) & done
wait
for x in core extra multilib kait2en mact2 grub ds schema; do [[ -s $t/$x ]] || fail "could not fetch data: $x"; done
if grep -h MISSING "$t"/src-*; then fail "local package sources"; else ok "$(cat "$t"/src-* | wc -l | tr -d ' ') local package sources are available"; fi

# 3. Every package must be in the repo that its variant uses
names() { sed -E 's/-[^-]+-[^-]+$//' "$@" | sort -u; }
for f in packages/*/PKGBUILD; do bash -c '. "$1"; printf "%s\n" "${pkgname[@]}"' _ "$f"; done > "$t/local"
for variant in full safe; do
    [[ $variant == full ]] && t2=kait2en || t2=mact2
    { names "$t"/{core,extra,multilib,$t2}; cat "$t/local"; } | sort -u > "$t/available"
    grep -hvE '^\s*(#|$)' profile/packages-common.txt "profile/packages-$variant.txt" | sort > "$t/all"; sort -u "$t/all" > "$t/wanted"
    missing=$(comm -13 "$t/available" "$t/wanted" | tr '\n' ' '); twice=$(uniq -d "$t/all" | tr '\n' ' ')
    [[ -z ${missing// } ]] && ok "variant $variant: $(wc -l < "$t/wanted" | tr -d ' ') packages all exist" || fail "variant $variant, not found: $missing"
    [[ -z ${twice// } ]] || fail "variant $variant, listed twice: $twice"
done
for d in $(bash -c 'for f in packages/*/PKGBUILD; do ( . "$f"; printf "%s\n" "${depends[@]}" "${makedepends[@]}" ); done' | sort -u); do
    { cat "$t/available"; names "$t/kait2en"; } | grep -qx "$d" || case $d in opengl-driver|ncurses|glib2|openssl|wayland|dbus|git|cmake|cargo) ;; *) fail "local package dependency does not exist: $d";; esac; done

if [[ -n $localsend ]]; then wait "$localsend" 2>/dev/null
    [[ $(cat "$t/localsend.end") == 0 ]] && ok "LocalSend between two computers: $(grep -c ^OK "$t/localsend") tests passed$(grep "^NOT TESTED" "$t/localsend" | sed 's/^/; /' | tr -d '\n')" || { fail "LocalSend"; grep -v "^OK" "$t/localsend"; }
else echo "NOT TESTED: LocalSend between two computers, dynos-localsend is not installed"; fi
[[ -z ${place:-} ]] || { wait "$place" 2>/dev/null; [[ $(cat "$t/place.end") == 0 ]] && ok "where the computer is: $(grep -c ^OK "$t/place") tests passed" || { fail "where the computer is"; grep -v "^OK" "$t/place"; }; }
# 4. Files that refer to each other
A=profile/airootfs
while read -r p; do case $p in *dynoshell*) continue;; esac; [[ -e $A${p%/} ]] || fail "profiledef refers to a missing file: $p"
done < <(grep -oE '\["/[^"]+"\]' profile/profiledef.sh | tr -d '[]"')
for f in "$A"/usr/local/bin/*; do grep -q "\"${f#"$A"}\"" profile/profiledef.sh || fail "has no execute permission: ${f#"$A"}"; done
[[ -f $A/etc/systemd/user/dynos-session.target ]] || fail "dynos-session.target is missing"
for s in pacman-init dynos-live dynos-firmware; do [[ -f $A/etc/systemd/system/$s.service ]] || fail "missing service: $s"; done
grep -rhoE '/usr/local/(lib/dynos|bin)/[a-z0-9.-]+' "$A" | sort -u | while read -r p; do [[ -e $A$p ]] || echo "$p"; done > "$t/refs"
[[ -s $t/refs ]] && fail "referred to but missing: $(tr '\n' ' ' < "$t/refs")" || ok "all files referred to exist"
grep -q 'vmlinuz-linux-t2' "$t/grub" || fail "upstream grub.cfg changed"
for o in --yes --hyprland-config --no-autostart; do grep -q -- "$o)" "$t/ds" || fail "DynoShell does not know $o"; done
for k in $(grep -oE '"(lock|idle|power)[A-Za-z]+": ' "$A/usr/local/bin/dynos-session" | tr -d '": '); do grep -q "k: \"$k\"" "$t/schema" || fail "unknown DynoShell setting: $k"; done
ok "external sources and DynoShell settings match"
echo; [[ $failed == 0 ]] && echo "All passed." || echo "$failed problems."; exit $((failed>0))
