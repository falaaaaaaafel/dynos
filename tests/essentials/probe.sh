#!/usr/bin/env bash
# Only for choosing: what each candidate weighs, brings along and looks like. Goes when the choice is made.
set -uo pipefail
out=$1; root=$(cd -- "$(dirname -- "$0")/../.." && pwd); mkdir -p "$out"; export LANG=C.UTF-8
all="bazaar gnome-software resources mission-center gnome-disk-utility gnome-clocks gnome-calendar shotwell gthumb amberol gnome-music lollypop rhythmbox elisa iotas gnote gnome-maps pika-backup deja-dup bitwarden gnome-font-viewer font-manager foliate gnome-connections wordbook hyprpicker eyedropper gnome-contacts gcolor3 showtime decibels"
if [[ $(id -u) == 0 ]]; then
    printf '[multilib]\nInclude = /etc/pacman.d/mirrorlist\n' >> /etc/pacman.conf
    pacman -Syu --noconfirm --needed git patch nodejs sway grim wtype dbus python-pillow python-gobject python-numpy at-spi2-core jq > "$out/pacman.log" 2>&1
    mkdir -p /tmp/edb; pacman -Sy --dbpath /tmp/edb >/dev/null
    c() { LC_ALL=C pacman -Sp --dbpath /tmp/edb --noconfirm --print-format %n "$@" 2>>"$out/closure.err" | sort -u; }
    base=$(grep -vE '^\s*(#|$)' "$root/profile/packages-common.txt" | grep -vxE 'dynos-apps|dynio|dynio-models|tether-bin|uxplay|phoneuse|binder_linux-dkms')
    deps=$(for f in "$root"/packages/{apps,dynio}/PKGBUILD; do ( . "$f"; printf '%s\n' "${depends[@]}" ); done | sed 's/[<>=].*//' | grep -vE '^dyn' | sort -u)
    c $base $deps > "$out/base.txt"; [[ -s $out/base.txt ]] || c $base > "$out/base.txt"; wc -l "$out/base.txt"
    size() { [[ $# == 0 ]] && { echo 0; return; }; LC_ALL=C pacman -Si --dbpath /tmp/edb "$@" 2>/dev/null | awk -F' : ' '/^Installed Size/{split($2,a," "); m=a[2]=="GiB"?1024:a[2]=="KiB"?1/1024:a[2]=="B"?1/1048576:1; s+=a[1]*m} END{printf "%.1f", s}'; }
    for p in $all; do c $base $deps $p > /tmp/with; new=$(comm -13 "$out/base.txt" /tmp/with | tr '\n' ' '); echo "SIZE $p $(size $p) MB itself, $(size $new) MB with: $new"; done | tee "$out/sizes.txt"
    pacman -S --noconfirm --needed $all adwaita-icon-theme adwaita-icon-theme-legacy inter-font papirus-icon-theme gsettings-desktop-schemas xorg-xwayland flatpak ffmpeg gvfs xdg-desktop-portal-gtk mako hyprland nautilus fuse3 noto-fonts >> "$out/pacman.log" 2>&1 || { tail -20 "$out/pacman.log"; exit 1; }
    for p in $all flatpak; do { echo "=== $p: $(pacman -Q $p)"; LC_ALL=C pacman -Qi $p | grep -E 'Description|Depends On|Optional|^   '; pacman -Qlq $p | grep -E 'autostart|/systemd/|dbus-1|polkit|\.desktop$|flatpakrepo|gschema.xml$|/usr/bin/.|remotes.d|udev'; } ; done > "$out/files.txt"
    { cat /etc/flatpak/remotes.d/* /usr/share/flatpak/remotes.d/*; cat /usr/share/polkit-1/rules.d/*latpak*; } > "$out/flatpak.txt" 2>&1
    mkdir -p "$out/desktop"; for p in $all; do for f in $(pacman -Qlq $p | grep -E '(applications|autostart|dbus-1/services|systemd/user)/.*[^/]$'); do cp "$f" "$out/desktop/$p-$(basename "$f")"; done; done
    git clone -q --depth 1 -b "$(sed -n 's/^DYNOSHELL=//p' "$root/build/build-iso.sh")" https://github.com/falaaaaaaafel/dynoshell /tmp/dynoshell || exit 1
    bash "$root/build/desktop-parts.sh" /tmp/dynoshell /tmp/parts || exit 1
    cp -r "$root/profile/airootfs/usr/share/." /usr/share/; glib-compile-schemas /usr/share/glib-2.0/schemas; useradd -m tester; chmod -R a+rwX "$out" /tmp/parts
    install -d -m 700 -o tester /tmp/run-tester; cp /usr/bin/sway /usr/local/bin/sway
    mkdir -p /run/dbus; dbus-daemon --system --fork; /usr/lib/systemd/systemd-udevd --daemon; udevadm trigger; 
    printf 'polkit.addRule(function(a, s) { if (s.user == "tester") return polkit.Result.YES; });\n' > /etc/polkit-1/rules.d/99-test.rules; chmod 644 /etc/polkit-1/rules.d/99-test.rules
    exec runuser -u tester -- env LANG=C.UTF-8 HOME=/home/tester XDG_RUNTIME_DIR=/tmp/run-tester dbus-run-session -- bash "$0" "$out"
fi
mkdir -p ~/.config/gtk-3.0 ~/.config/gtk-4.0 ~/.config/sway ~/Pictures ~/Music ~/Documents; cd ~
sed -n '/^cat > \/tmp\/css.js/,/^JS$/p' "$root/tests/bars/run.sh" > /tmp/css.sh; bash /tmp/css.sh; node /tmp/css.js || exit 1
cp /usr/share/dynos/gtk/4.css ~/.config/gtk-4.0/dynos.css
echo 'windowcontrols > button:disabled, windowcontrols > button:disabled > image { opacity: 1; filter: none; }' >> ~/.config/gtk-4.0/gtk.css
printf '[Settings]\ngtk-decoration-layout=close,minimize,maximize:\ngtk-theme-name=dynOS\ngtk-icon-theme-name=Papirus\ngtk-font-name=Inter 11\n' | tee ~/.config/gtk-3.0/settings.ini > ~/.config/gtk-4.0/settings.ini
gsettings set org.gnome.desktop.wm.preferences button-layout 'close,minimize,maximize:'; gsettings set org.gnome.desktop.interface gtk-theme dynOS; gsettings set org.gnome.desktop.interface font-name 'Inter 11'; gsettings set org.gnome.desktop.interface toolkit-accessibility true
printf 'output HEADLESS-1 mode 2400x1500 scale 2\ndefault_border none\ndefault_floating_border none\nfocus_follows_mouse no\nxwayland enable\nseat * hide_cursor 100\nfor_window [app_id=".*"] floating enable\n' > ~/.config/sway/config
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1 MOZ_ENABLE_WAYLAND=1
sway > "$out/sway.log" 2>&1 & for _ in {1..50}; do SWAYSOCK=$(ls "$XDG_RUNTIME_DIR"/sway-ipc.*.sock 2>/dev/null | head -1); [[ -n $SWAYSOCK ]] && break; sleep 0.2; done
export SWAYSOCK WAYLAND_DISPLAY; WAYLAND_DISPLAY=$(cd "$XDG_RUNTIME_DIR" && ls -d wayland-? | head -1); sleep 1; export DISPLAY=:0
dbus-update-activation-environment WAYLAND_DISPLAY DISPLAY SWAYSOCK GSK_RENDERER
cp /usr/share/backgrounds/dynos/*.jpg ~/Pictures/
i=0; for t in "Ohm:Series" "Ohm:Parallel" "Hertz:Beats" "Hertz:Standing Wave"; do i=$((i+1)); ffmpeg -loglevel error -f lavfi -i "sine=frequency=$((220*i)):duration=20" -metadata artist="${t%:*}" -metadata album="${t%:*} One" -metadata title="${t#*:}" -metadata track=$i ~/Music/$i.flac; done
printf '# A note\n\nWhat goes up must come *down*.\n' > ~/Documents/note.md
procs() { ps -eo user,args --no-headers | grep -vE 'ps -eo|grep|sleep|\[' | sort -u; }
look() { local name=$1 wait=$2 pid; shift 2; procs > /tmp/p0; echo "=== $name"
    "$@" > "$out/$name.log" 2>&1 & pid=$!; sleep "$wait"
    grim "$out/$name.png"; swaymsg -t get_tree | jq -c '.. | objects | select(.app_id? or .window_properties?) | {app_id,name,rect,wp:.window_properties.class}' 2>/dev/null
    timeout 20 python3 "$root/tests/essentials/ui.py" tree . > "$out/$name.tree" 2>&1
    ps -eo user,rss,args --no-headers | sort > /tmp/p1r; procs > /tmp/p1; echo "runs with it:"; comm -13 /tmp/p0 /tmp/p1
    swaymsg -q '[title=".*"] kill'; sleep 4; procs > /tmp/p2; echo "stays after closing:"; comm -13 /tmp/p0 /tmp/p2; kill $pid 2>/dev/null; wait $pid 2>/dev/null; }
{ flatpak remotes --system --columns=name,url,options; echo "code $?"; } 2>&1 | sed 's/^/FLATPAK /'
look bazaar 45 bazaar
look gnome-software 30 gnome-software
look resources 8 resources
look mission-center 10 missioncenter
look disks 10 gnome-disks
look clocks 6 gnome-clocks
look calendar 10 gnome-calendar
look shotwell 12 shotwell
look gthumb 8 gthumb ~/Pictures
look amberol 6 amberol ~/Music
look gnome-music 15 gnome-music
look lollypop 10 lollypop
look rhythmbox 8 rhythmbox
look elisa 10 elisa
look iotas 6 iotas
look gnote 6 gnote
look maps 25 gnome-maps
look pika 6 pika-backup
look deja 6 deja-dup
look bitwarden 12 bitwarden-desktop
look font-viewer 6 gnome-font-viewer
look font-manager 8 font-manager
look foliate 6 foliate
look connections 6 gnome-connections
look wordbook 10 wordbook
look eyedropper 5 eyedropper
exit 0
