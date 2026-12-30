#!/usr/bin/env bash
# Opens real apps where they show most of their shortcuts, and takes pictures of them.   usage: look.sh FOLDER [APP...]
set -uo pipefail
out=$1; shift; only=" $* "; here=$(cd -- "$(dirname -- "$0")" && pwd); mkdir -p "$out"; cd ~ || exit 1
mkdir -p ~/.config/sway ~/mail ~/work
cat > ~/.config/sway/config <<'C'
output HEADLESS-1 mode 2560x1600 scale 2
default_border none
default_floating_border none
xwayland enable
C
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1 MOZ_ENABLE_WAYLAND=1 NO_AT_BRIDGE=1
sway > "$out/sway.log" 2>&1 & sway=$!
for _ in {1..50}; do SWAYSOCK=$(ls "$XDG_RUNTIME_DIR"/sway-ipc.*.sock 2>/dev/null | head -1); [[ -n $SWAYSOCK ]] && break; sleep 0.2; done
[[ -n $SWAYSOCK ]] || { echo "sway did not start"; cat "$out/sway.log"; exit 1; }
export SWAYSOCK WAYLAND_DISPLAY DISPLAY=:0 XDG_SESSION_TYPE=wayland; WAYLAND_DISPLAY=$(cd "$XDG_RUNTIME_DIR" && ls -d wayland-? | head -1); sleep 1
rm -f ~/pointer; mkfifo ~/pointer; python3 "$here/pointer.py" ~/pointer 1280 800 > "$out/pointer.log" 2>&1 & mouse=$!
wtype -s 3000000 & keyboard=$!   # an app hears a key only from a keyboard that was there before it
dbus-update-activation-environment WAYLAND_DISPLAY DISPLAY XDG_CURRENT_DESKTOP 2>/dev/null

echo 'user_pref("app.use_without_mail_account", true); user_pref("mailnews.start_page.enabled", false);' > ~/mail/user.js
mkdir -p ~/fox "$HOME/.config/Code - OSS/User"; echo 'user_pref("datareporting.policy.dataSubmissionEnabled", false); user_pref("browser.aboutwelcome.enabled", false); user_pref("browser.shell.checkDefaultBrowser", false); user_pref("termsofuse.bypassNotification", true); user_pref("browser.preonboarding.enabled", false); user_pref("browser.dom.window.dump.enabled", true); user_pref("devtools.console.stdout.chrome", true); user_pref("devtools.console.stdout.content", true); user_pref("browser.startup.couldRestoreSession.count", -1);' > ~/fox/user.js
echo '{"workbench.startupEditor": "none", "chat.disableAIFeatures": true, "window.titleBarStyle": "custom", "telemetry.telemetryLevel": "off"}' > "$HOME/.config/Code - OSS/User/settings.json"
echo 'A line of text' > ~/work/note.txt; printf 'print("hello")\n' > ~/work/hello.py
pointer() { echo "$*" > ~/pointer; sleep 0.3; }
key() {     # key ctrl shift p: the last word is the key, those before it are held
    local with=() i; for i in "${@:1:$#-1}"; do with+=(-M "$i"); done
    timeout 5 wtype -s 80 "${with[@]}" -s 40 -k "${@: -1}"; sleep "${pause:-0.8}"
}
shot() { timeout 20 grim "$out/$1.png" && echo "picture $1"; }
heard() { key ctrl a; key ctrl x; shot "$1-heard"; }                     # a shortcut works: the line of text is gone
again() { key ctrl r; sleep 2; }                                         # an extension that is new comes after the first page
heard_page() { key Escape; key Escape; key ctrl k; shot "$1-heard"; }    # the page turns green
wanted() { [[ $only == "  " || $only == *" $1 "* ]]; }
begin() {   # begin NAME SECONDS command...: how long it takes until its window is there is measured
    local name=$1 wait=$2 at i; shift 2; at=$(date +%s%N)
    echo "$name"; setsid "$@" > "$out/$name.log" 2>&1 & pid=$!
    for ((i = 0; i < 600; i++)); do swaymsg -t get_tree | grep -q '"pid"' && break; sleep 0.05; done
    echo "$name $(( ($(date +%s%N) - at) / 1000000 ))" >> "$out/times.txt"
    swaymsg -t get_tree | python3 -c 'import json, sys
def walk(n):
    if n.get("pid"): yield n.get("app_id") or (n.get("window_properties") or {}).get("class")
    for c in n.get("nodes", []) + n.get("floating_nodes", []): yield from walk(c)
print(sys.argv[1], *walk(json.load(sys.stdin)))' "$name" >> "$out/classes.txt"
    sleep "$wait"; pointer 1200 790
}
finish() { swaymsg -q '[title=".*"] kill'; sleep 1; { kill -- -$pid; sleep 0.5; kill -9 -- -$pid; pkill -9 -f "/electron|/codium|/obsidian"; } 2>/dev/null; swaymsg -q '[title=".*"] kill'; sleep 0.5; }
python3 -m http.server -d "$here" 8900 > /dev/null 2>&1 & server=$!
page=http://localhost:8900/page.html

if wanted thunderbird; then begin thunderbird 14 thunderbird --profile ~/mail; shot thunderbird; key alt f; shot thunderbird-menu; finish; fi
if wanted firefox; then begin firefox 9 firefox --new-instance --profile ~/fox "$page"; shot firefox-page; key alt f; shot firefox-menu; heard_page firefox; finish; fi
if wanted chromium; then rm -rf ~/.config/chromium; begin chromium 9 chromium --ozone-platform=wayland "$page"; again; shot chromium-page; key alt f; sleep 1; shot chromium-menu; heard_page chromium; finish; fi
if wanted writer; then
    begin writer 14 soffice --norestore --nologo --writer ~/work/note.txt; heard writer; key ctrl z; key alt f; shot writer-menu; key Escape; key Escape
    pointer 130 60; pointer 134 62; sleep 2.5; shot writer-tooltip; finish
    printf 'Copy with Ctrl+C.\n' > ~/work/letter.txt; soffice --headless --convert-to pdf:writer_pdf_Export --outdir "$out" ~/work/letter.txt > /dev/null 2>&1
    pdftoppm -r 192 -png -singlefile "$out/letter.pdf" "$out/letter-pdf"; pdftotext "$out/letter.pdf" - | tee "$out/letter-pdf.txt"
fi
if wanted editor; then begin editor 4 gnome-text-editor --standalone ~/work/note.txt; heard editor; key ctrl z; key F10; shot editor-menu; key Escape; key ctrl question; sleep 1; shot editor-shortcuts; finish; fi
if wanted files; then begin files 5 nautilus --new-window /usr; key F10; shot files-menu; key Escape; key ctrl question; sleep 1; shot files-shortcuts; finish; fi
# GTK 3 does not listen to the keyboard of wtype.
if wanted mousepad; then begin mousepad 3 mousepad ~/work/note.txt; pointer 16 8; pointer click; sleep 1; shot mousepad-menu; finish; fi
if wanted featherpad; then begin featherpad 3 featherpad --standalone ~/work/note.txt; key alt f; shot featherpad-menu; key Escape; key Escape; heard featherpad; finish; fi
if wanted kate; then begin kate 5 kate ~/work/note.txt; key alt f; shot kate-menu; key Escape; key Escape; heard kate; finish; fi
if wanted code; then begin code 18 code --disable-gpu --ozone-platform=wayland --disable-workspace-trust --skip-welcome ~/work ~/work/note.txt; key Escape; pointer 660 17; pointer click; sleep 2; shot code-palette; key Escape; heard code; key alt f; shot code-menu; finish; fi
if wanted obsidian; then
    mkdir -p ~/.config/obsidian ~/vault/.obsidian; echo '{"vaults":{"0123456789abcdef":{"path":"'"$HOME"'/vault","ts":1,"open":true}}}' > ~/.config/obsidian/obsidian.json
    begin obsidian 16 obsidian --disable-gpu --ozone-platform=wayland; shot obsidian; key ctrl p; sleep 1; shot obsidian-palette; finish
fi
if wanted firefox-loose; then mkdir -p ~/fox2; cp ~/fox/user.js ~/fox2/; begin firefox-loose 12 /srv/loose/firefox/firefox --new-instance --profile ~/fox2 "$page"; shot firefox-loose-page; key alt f; shot firefox-loose-menu; heard_page firefox-loose; finish; fi
if wanted obsidian-loose; then
    mkdir -p ~/.config/obsidian ~/vault/.obsidian; echo '{"vaults":{"0123456789abcdef":{"path":"'"$HOME"'/vault","ts":1,"open":true}}}' > ~/.config/obsidian/obsidian.json
    begin obsidian-loose 25 /srv/loose/obsidian.AppImage --appimage-extract-and-run --no-sandbox --disable-gpu --ozone-platform=wayland; shot obsidian-loose; key ctrl p; sleep 1; shot obsidian-loose-palette; finish
fi
if wanted kitty; then begin kitty 3 kitty --config NONE -o font_size=14 sh -c 'printf "  Ctrl+C stops, Ctrl+Shift+P opens, CTRL alone\n  | column | column |\n  ctrl-z    x\n  A line of text\n"; trap "clear; echo stopped; sleep 60" INT; sleep 60'; shot kitty; key ctrl c; shot kitty-heard; finish; fi

if [[ $only == *" times "* ]]; then     # how long an app takes until its window is there, six times each
    for _ in 1 2 3 4 5 6; do
        for app in "firefox --new-instance --profile $HOME/fox $page" "chromium --no-first-run --ozone-platform=wayland $page" "gnome-text-editor --standalone $HOME/work/note.txt" "kate $HOME/work/note.txt" "thunderbird --profile $HOME/mail"; do
            command -v "${app%% *}" > /dev/null && { begin "times-${app%% *}" 2 $app; finish; }
        done
    done
fi

for app in ${flatpaks:-}; do
    wanted "$app" || continue; name=flatpak-${app##*.}
    case $app in
        *TextEditor) begin "$name" 6 flatpak run "$app" --standalone ~/work/note.txt; heard "$name"; key ctrl z; key F10; shot "$name-menu"; key Escape; key ctrl question; sleep 1; shot "$name-shortcuts";;
        *kwrite|*kate) begin "$name" 7 flatpak run "$app" ~/work/note.txt; key alt f; shot "$name-menu"; key Escape; key Escape; heard "$name";;
        *firefox) own=~/.var/app/$app/fox; mkdir -p "$own"; cp ~/fox/user.js "$own/"; begin "$name" 14 flatpak run "$app" --new-instance --profile "$own" "$page"; shot "$name-page"; key alt f; shot "$name-menu"; heard_page "$name";;
        *Chromium) rm -rf ~/.var/app/$app/config/chromium; begin "$name" 14 flatpak run "$app" --ozone-platform=wayland "$page"; again; shot "$name-page"; key alt f; sleep 1; shot "$name-menu"; heard_page "$name";;
        *codium) begin "$name" 20 flatpak run "$app" --ozone-platform=wayland --disable-workspace-trust --skip-welcome ~/work ~/work/note.txt; key Escape; heard "$name"; key ctrl z; key ctrl shift p; sleep 2; shot "$name-palette"; key Escape; key alt f; shot "$name-menu";;
        *Obsidian) own=~/.var/app/$app/config/obsidian; mkdir -p "$own" "$own/vault/.obsidian"; echo '{"vaults":{"0123456789abcdef":{"path":"'"$own"'/vault","ts":1,"open":true}}}' > "$own/obsidian.json"
            begin "$name" 18 flatpak run "$app" --ozone-platform=wayland; shot "$name"; key ctrl p; sleep 1; shot "$name-palette";;
        *) begin "$name" 12 flatpak run "$app"; shot "$name";;
    esac
    finish; flatpak kill "$app" 2>/dev/null
done
for app in ${snaps:-}; do
    name=snap-$app
    case $app in
        firefox) own=~/snap/firefox/common/fox; mkdir -p "$own"; cp ~/fox/user.js "$own/"; begin "$name" 20 snap run firefox --new-instance --profile "$own" "$page"; shot "$name-page"; key alt f; shot "$name-menu"; heard_page "$name";;
        chromium) begin "$name" 20 snap run chromium --no-first-run --ozone-platform=wayland "$page"; again; shot "$name-page"; key alt f; sleep 1; shot "$name-menu"; heard_page "$name";;
        code) begin "$name" 20 snap run code --disable-gpu --ozone-platform=wayland --disable-workspace-trust --skip-welcome ~/work ~/work/note.txt; key Escape; pointer 660 17; pointer click; sleep 2; shot "$name-palette"; key Escape; heard "$name"; key alt f; shot "$name-menu";;
        *) begin "$name" 12 snap run "$app" ~/work/note.txt; heard "$name"; key ctrl z; key F10; shot "$name-menu"; key Escape; key ctrl question; sleep 1; shot "$name-shortcuts";;
    esac
    finish
done
kill $server $mouse $keyboard $sway 2>/dev/null; exit 0
