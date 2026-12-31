#!/usr/bin/env bash
# Where the lights of apps with a bar of their own are, measured in the picture: GTK 3, GTK 4, Firefox, Thunderbird.
# The compositor and the apps of dynOS have them from the same law (shell/look/Corner.js, 5); here it is about apps that only
# read our styles. Runs in an Arch container without a virtual machine, in about 4 minutes. In a compositor without the room
# of dynOS (10 px), so everything lies 10 px further up and to the left.
#   docker run --rm -v "$PWD:/dynos" archlinux:latest bash /dynos/tests/bars/run.sh /dynos/bars-results
set -uo pipefail
out=$1; root=$(cd -- "$(dirname -- "$0")/../.." && pwd); mkdir -p "$out"; export LANG=C.UTF-8
if [[ $(id -u) == 0 ]]; then
    pacman -Syu --noconfirm --needed git patch nodejs sway grim dbus python-pillow python-gobject python-numpy nautilus gnome-text-editor file-roller gtk3-demos gtk4-demos \
        gnome-calculator firefox thunderbird libadwaita adwaita-icon-theme adwaita-icon-theme-legacy inter-font gsettings-desktop-schemas xorg-xwayland python-fonttools python-brotli > "$out/pacman.log" 2>&1 || { tail -20 "$out/pacman.log"; exit 1; }
    git clone -q --depth 1 -b "$(sed -n 's/^DYNOSHELL=//p' "$root/build/build-iso.sh")" https://github.com/falaaaaaaafel/dynoshell /tmp/dynoshell || exit 1
    bash "$root/build/desktop-parts.sh" /tmp/dynoshell /tmp/parts || exit 1
    cp -r "$root/profile/airootfs/usr/share/." /usr/share/; cp -r "$root/profile/airootfs/usr/lib/firefox" "$root/profile/airootfs/usr/lib/thunderbird" /usr/lib/
    # The keys of a Mac, as pacman's hooks bring them (tests/keys/dress.sh)
    cp -r "$root/profile/airootfs/usr/local/." /usr/local/; cp -r "$root/profile/airootfs/etc/fonts/." /etc/fonts/; chmod 755 /usr/local/lib/dynos/*
    python3 "$root/build/make-labels.py" / > "$out/keys.log" 2>&1; { /usr/local/lib/dynos/sign-keys --all; /usr/local/lib/dynos/label-keys; fc-cache -r; } >> "$out/keys.log" 2>&1
    glib-compile-schemas /usr/share/glib-2.0/schemas; useradd -m tester; chmod -R a+rwX "$out" /tmp/parts
    install -d -m 700 -o tester /tmp/run-tester
    cp /usr/bin/sway /usr/local/bin/sway    # a copy has no file capabilities, with which a container refuses to start it
    exec runuser -u tester -- env LANG=C.UTF-8 HOME=/home/tester XDG_RUNTIME_DIR=/tmp/run-tester dbus-run-session -- bash "$0" "$out"
fi

mkdir -p ~/.config/gtk-3.0 ~/.config/gtk-4.0 ~/.config/sway; cd ~
cat > /tmp/css.js <<'JS'
const fs = require("fs"), vm = require("vm"), path = require("path"), folder = "/tmp/parts/dynoshell/components/data"
function load(name) {
  const at = path.join(folder, name), text = fs.readFileSync(at, "utf8"), scope = { console }
  for (const [, file, as] of text.matchAll(/^\.import "([^"]+)" as (\w+)/gm)) scope[as] = load(path.relative(folder, path.join(path.dirname(at), file)))
  vm.createContext(scope); vm.runInContext(text.replace(/^\.(pragma|import).*$/gm, ""), scope); return scope
}
const bars = load("TitleBars.js"), home = process.env.HOME
fs.writeFileSync(home + "/.config/gtk-3.0/gtk.css", bars.gtkCss('{"on":true}', 3)); fs.writeFileSync(home + "/.config/gtk-4.0/gtk.css", bars.gtkCss('{"on":true}', 4))
JS
node /tmp/css.js || exit 1
cp /usr/share/dynos/gtk/4.css ~/.config/gtk-4.0/dynos.css; cp ~/.config/gtk-4.0/gtk.css "$out/gtk-4.css"; cp ~/.config/gtk-3.0/gtk.css "$out/gtk-3.css"
# sway cannot minimize, so GTK 4 draws two of the lights pale: here it is about where they are.
echo 'windowcontrols > button:disabled, windowcontrols > button:disabled > image { opacity: 1; filter: none; }' >> ~/.config/gtk-4.0/gtk.css
printf '[Settings]\ngtk-decoration-layout=close,minimize,maximize:\ngtk-theme-name=dynOS\ngtk-font-name=Inter 11\n' | tee ~/.config/gtk-3.0/settings.ini > ~/.config/gtk-4.0/settings.ini
gsettings set org.gnome.desktop.wm.preferences button-layout 'close,minimize,maximize:'; gsettings set org.gnome.desktop.interface gtk-theme dynOS; gsettings set org.gnome.desktop.interface font-name 'Inter 11'
cat > ~/.config/sway/config <<'S'
output HEADLESS-1 mode 1800x1200 scale 2
default_border none
default_floating_border none
focus_follows_mouse no
xwayland enable
seat * hide_cursor 100
S
hash -r
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1 MOZ_ENABLE_WAYLAND=1 NO_AT_BRIDGE=1
sway > "$out/sway.log" 2>&1 & for _ in {1..50}; do SWAYSOCK=$(ls "$XDG_RUNTIME_DIR"/sway-ipc.*.sock 2>/dev/null | head -1); [[ -n $SWAYSOCK ]] && break; sleep 0.2; done
[[ -n $SWAYSOCK ]] || { echo "sway did not start"; cat "$out/sway.log"; exit 1; }
export SWAYSOCK WAYLAND_DISPLAY; WAYLAND_DISPLAY=$(cd "$XDG_RUNTIME_DIR" && ls -d wayland-? | head -1); sleep 1; export DISPLAY=:0
mkdir -p ~/mail; echo 'user_pref("app.use_without_mail_account", true); user_pref("mailnews.start_page.enabled", false);' > ~/mail/user.js
echo hello > ~/note.txt

failed=0
look() {   # look NAME SECONDS command...: opens an app, and measures the lights in its picture on both kinds of screens
    local name=$1 wait=$2 pid; shift 2
    "$@" > "$out/$name.log" 2>&1 & pid=$!
    for scale in 2 1; do
        swaymsg -q output HEADLESS-1 scale $scale; [[ $scale == 2 ]] && sleep "$wait" || sleep 2
        grim "$out/$name-$scale.png" && python3 "$root/tests/bars/measure.py" "$name" "$out/$name-$scale.png" $scale 0 ${only:-3} || failed=$((failed+1))
    done
    swaymsg -q '[title=".*"] kill'; sleep 1; kill $pid 2>/dev/null; wait $pid 2>/dev/null
}
look files 6 nautilus --new-window /usr
look editor 5 gnome-text-editor --standalone ~/note.txt
look editor-x11 5 env GDK_BACKEND=x11 gnome-text-editor --standalone ~/note.txt
look archive 5 file-roller
look calculator 5 gnome-calculator
look gtk4-demo 5 gtk4-demo
only=1 look gtk4-title 5 gtk4-demo --run=headerbar      # cannot be minimized or resized: one light
look gtk3-demo 5 gtk3-demo
look firefox 12 firefox --new-instance about:blank
look thunderbird 14 thunderbird --profile ~/mail
echo "$failed wrong"; exit $((failed > 0))
