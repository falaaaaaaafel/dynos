#!/usr/bin/env bash
# The apps of other people that dynOS brings along (usr/share/dynos/apps.conf): each is opened with our look, does one real thing,
# keeps it after it was closed, and leaves nothing running. In an Arch container on headless sway, without a virtual machine.
#   docker run --rm --privileged -v /dev:/dev -v "$PWD:/dynos" archlinux:latest bash /dynos/tests/essentials/run.sh /dynos/essentials-results APP...
set -uo pipefail
out=$1; shift; root=$(cd -- "$(dirname -- "$0")/../.." && pwd); mkdir -p "$out"; export LANG=en_US.UTF-8
if [[ $(id -u) == 0 ]]; then
    declare -A package=([nova]=bazaar [entropy]=resources [mass]=gnome-disk-utility [pendulum]=gnome-clocks [epoch]=thunderbird [spectra]=shotwell [resonance]="lollypop gst-libav"
        [quark]=iotas [meridian]=gnome-maps [tachyon]=pika-backup [lattice]=gnome-font-viewer [bitwarden]=bitwarden)
    printf '[multilib]\nInclude = /etc/pacman.d/mirrorlist\n' >> /etc/pacman.conf; sed -i '/^NoExtract/d' /etc/pacman.conf
    want=(); for a in "$@"; do want+=(${package[$a]}); done
    pacman -Syu --noconfirm --needed git patch nodejs jq sway swaybg grim wtype dbus python-pillow python-gobject python-numpy python-fonttools libheif python-pywayland wlr-protocols pkgconf at-spi2-core xdg-user-dirs xdg-desktop-portal-gtk flatpak gnome-keyring \
        adwaita-icon-theme adwaita-icon-theme-legacy papirus-icon-theme inter-font noto-fonts gsettings-desktop-schemas xorg-xwayland ffmpeg gvfs gptfdisk dosfstools exfatprogs btrfs-progs \
        pipewire pipewire-pulse wireplumber playerctl libnotify "${want[@]}" > "$out/pacman.log" 2>&1 || { tail -20 "$out/pacman.log"; exit 1; }
    echo 'en_US.UTF-8 UTF-8' >> /etc/locale.gen; locale-gen >/dev/null
    git clone -q --depth 1 -b "$(sed -n 's/^DYNOSHELL=//p' "$root/build/build-iso.sh")" https://github.com/falaaaaaaafel/dynoshell /tmp/dynoshell || exit 1
    bash "$root/build/desktop-parts.sh" /tmp/dynoshell /tmp/parts || exit 1
    a=$root/profile/airootfs; cp -r "$a/usr/share/." /usr/share/; cp -r "$a/usr/lib/thunderbird" /usr/lib/; cp "$a/etc/xdg/mimeapps.list" /etc/xdg/; mkdir -p /var/lib/flatpak/overrides; cp "$a/var/lib/flatpak/overrides/global" /var/lib/flatpak/overrides/; mkdir -p /usr/local/lib/dynos; cp "$a"/usr/local/lib/dynos/* /usr/local/lib/dynos/
    chmod 755 /usr/local/lib/dynos/*; python3 "$root/build/make-labels.py" /; /usr/local/lib/dynos/label-keys; glib-compile-schemas /usr/share/glib-2.0/schemas; /usr/local/lib/dynos/name-apps; gtk-update-icon-cache -qf /usr/share/icons/hicolor
    bash -c "$(sed -n 's/^Exec = //p' /usr/share/libalpm/hooks/92-dynos-store.hook)"; echo "the store's hook: $?"      # pacman does it in the image
    useradd -m -G wheel tester; chmod -R a+rwX "$out" /tmp/parts; install -d -m 700 -o tester /tmp/run-tester; cp /usr/bin/sway /usr/local/bin/sway
    # The services of the system. There is no seat here, so everybody counts as sitting at the computer; the rule of dynOS comes first.
    echo 'polkit.addRule(function (action, subject) { if (subject.user === "tester") return polkit.Result.YES; });' > /etc/polkit-1/rules.d/99-test.rules; chmod 644 /etc/polkit-1/rules.d/99-test.rules
    [[ -s /etc/machine-id ]] || dbus-uuidgen > /etc/machine-id
    mkdir -p /run/dbus; dbus-daemon --system --fork; /usr/lib/systemd/systemd-udevd --daemon
    export DBUS_SYSTEM_BUS_ADDRESS=unix:path=/run/dbus/system_bus_socket
    ( /usr/lib/polkit-1/polkitd > "$out/polkit.log" 2>&1 & ); sleep 1
    [[ -x /usr/lib/udisks2/udisksd ]] && ( /usr/lib/udisks2/udisksd > "$out/udisks.log" 2>&1 & )
    [[ -x /usr/lib/accounts-daemon ]] && ( /usr/lib/accounts-daemon > "$out/accounts.log" 2>&1 & )
    ( /usr/lib/flatpak-system-helper > "$out/flatpak-helper.log" 2>&1 & )
    if [[ " $* " == *" mass "* ]]; then
        # A stick, and the disk inside a Mac with macOS on it. The computer takes the second for a disk of its own.
        echo 'ENV{ID_PART_TABLE_UUID}=="5ca1ab1e-0000-4000-8000-000000000001", ENV{UDISKS_SYSTEM}="1"
ENV{ID_PART_ENTRY_UUID}=="5ca1ab1e-*", ENV{UDISKS_SYSTEM}="1"' > /etc/udev/rules.d/99-test.rules; udevadm control --reload
        truncate -s 300M /tmp/stick.img; truncate -s 300M /tmp/mac.img
        sgdisk -U 5ca1ab1e-0000-4000-8000-000000000001 -n 1:0:+40M -t 1:ef00 -u 1:5ca1ab1e-0000-4000-8000-000000000011 -n 2:0:+200M -t 2:7c3457ef-0000-11aa-aa11-00306543ecac -c 2:"Macintosh HD" -u 2:5ca1ab1e-0000-4000-8000-000000000012 /tmp/mac.img > /dev/null
        losetup -fP --show /tmp/stick.img > /tmp/stick; losetup -fP --show /tmp/mac.img > /tmp/mac; udevadm trigger; udevadm settle; chmod 644 /tmp/stick /tmp/mac
    fi
    if [[ " $* " == *" tachyon "* ]]; then      # an external drive, plugged in; Tachyon leaves 2 GB of it free
        truncate -s 6G /tmp/drive.img; mkfs.ext4 -q -L Gravity -E root_owner="$(id -u tester):$(id -g tester)" /tmp/drive.img; losetup -f --show /tmp/drive.img > /tmp/drive; chmod 644 /tmp/drive; udevadm trigger; udevadm settle
    fi
    runuser -u tester -- env LANG=en_US.UTF-8 HOME=/home/tester XDG_RUNTIME_DIR=/tmp/run-tester dbus-run-session -- bash "$0" "$out" "$@"; code=$?
    umount /run/media/tester/* 2>/dev/null; for l in /tmp/stick /tmp/mac /tmp/drive; do [[ -f $l ]] && losetup -d "$(< "$l")"; done
    exit $code
fi

mkdir -p ~/.config/gtk-3.0 ~/.config/gtk-4.0 ~/.config/sway; cd ~; xdg-user-dirs-update; export XDG_CURRENT_DESKTOP=Hyprland
sed -n '/^cat > \/tmp\/css.js/,/^JS$/p' "$root/tests/bars/run.sh" > /tmp/css.sh; bash /tmp/css.sh; node /tmp/css.js || exit 1
cp /usr/share/dynos/gtk/4.css ~/.config/gtk-4.0/dynos.css; mkdir -p ~/.themes; for t in dynOS dynOS-dark; do cp -rT "/usr/share/themes/$t" ~/.themes/"$t"; done      # as dynos-session does
echo 'windowcontrols > button:disabled, windowcontrols > button:disabled > image { opacity: 1; filter: none; }' >> ~/.config/gtk-4.0/gtk.css    # sway cannot minimize
printf '[Settings]\ngtk-decoration-layout=close,minimize,maximize:\ngtk-theme-name=dynOS\ngtk-icon-theme-name=Papirus\ngtk-font-name=Inter 10\n' | tee ~/.config/gtk-3.0/settings.ini > ~/.config/gtk-4.0/settings.ini
g() { gsettings set org.gnome.desktop.interface "$@"; }
gsettings set org.gnome.desktop.wm.preferences button-layout 'close,minimize,maximize:'; g gtk-theme dynOS; g font-name 'Inter 10'; g toolkit-accessibility true; g icon-theme Papirus
cat > ~/.config/sway/config <<'C'
output HEADLESS-1 mode 2560x1600 scale 2
output HEADLESS-1 bg /usr/share/backgrounds/dynos/newton-orbits-light.jpg fill
default_border none
default_floating_border none
focus_follows_mouse no
xwayland enable
for_window [title=".*"] floating enable
C
export WLR_BACKENDS=headless WLR_RENDERER=pixman WLR_LIBINPUT_NO_DEVICES=1 GSK_RENDERER=cairo LIBGL_ALWAYS_SOFTWARE=1 MOZ_ENABLE_WAYLAND=1 GNOME_ACCESSIBILITY=1
sway > "$out/sway.log" 2>&1 & for _ in {1..50}; do SWAYSOCK=$(ls "$XDG_RUNTIME_DIR"/sway-ipc.*.sock 2>/dev/null | head -1); [[ -n $SWAYSOCK ]] && break; sleep 0.2; done
[[ -n $SWAYSOCK ]] || { echo "sway did not start"; cat "$out/sway.log"; exit 1; }
export SWAYSOCK WAYLAND_DISPLAY DISPLAY=:0; WAYLAND_DISPLAY=$(cd "$XDG_RUNTIME_DIR" && ls -d wayland-? | head -1); sleep 1
dbus-update-activation-environment WAYLAND_DISPLAY DISPLAY SWAYSOCK GSK_RENDERER XDG_CURRENT_DESKTOP XDG_RUNTIME_DIR
pipewire & sleep 0.5; wireplumber & pipewire-pulse & sleep 1; printf '\n' | gnome-keyring-daemon --unlock --components=secrets >/dev/null 2>&1
python3 -W ignore "$root/tests/essentials/mouse.py" > "$out/mouse.log" 2>&1 & for _ in {1..50}; do grep -q "a mouse is there" "$out/mouse.log" && break; sleep 0.2; done; grep -q "a mouse is there" "$out/mouse.log" || { cat "$out/mouse.log"; exit 1; }; swaymsg seat seat0 cursor set 1279 799 > /dev/null
exec python3 -W ignore "$root/tests/essentials/apps_test.py" "$out" "$@"
