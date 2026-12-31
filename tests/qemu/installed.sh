. /run/test/common.sh
echo "INFO   $(. /etc/os-release; echo "$PRETTY_NAME"), kernel $(uname -r)"
wait_for 'systemctl is-active sddm' 60
wait_for 'pgrep -u sddm -f sddm-greeter' 60; sleep 10
check "login screen (SDDM) is shown" 'systemctl is-active sddm && pgrep -u sddm -f sddm-greeter && pgrep -u sddm weston'
check "login screen uses the dynOS theme" '! journalctl -b --no-pager | grep -E "sddm-greeter.*(Main.qml:[0-9]+|[Ff]allback|not installed)"'
check "account is created" 'id tester | grep -q wheel'
check "live account and passwordless sudo are removed" '! id liveuser && ! test -e /etc/sudoers.d/99-dynos-live && visudo -c'
check "the services that only containers need stay out of the memory" '! pgrep "systemd-(userdbd|userwor|nsresou)"'
check "root is locked" 'passwd -S root | grep -qE "^root L"'
check "account password is correct" 'printf "secret12\n" | runuser -u tester -- sudo -S -k -p "" true'
check "installer is not left behind" '! test -e /usr/share/applications/org.dynos.Installer.desktop'
check "installer on the SSD is still intact" 'mkdir -p /run/x && mount -o ro /dev/nvme0n1p3 /run/x && test -s /run/x/dynos.iso; r=$?; umount /run/x; exit $r'
check "firmware is carried over" 'test -s "/usr/lib/firmware/brcm/brcmfmac4377b3-pcie.apple,formosa.bin"'
check "apps find the letters of dynOS" '[[ $(fc-match -f %{family} Inter) == Inter* && $(fc-match -f %{family} "JetBrains Mono") == JetBrains* ]]'
check "time zone and language" 'readlink /etc/localtime | grep -q Jakarta && grep -qx LANG=en_US.UTF-8 /etc/locale.conf && [[ $(LC_ALL=en_US.UTF-8 locale charmap 2>&1) == UTF-8 && $(locale -a | grep -ciE "^(en_US|id_ID)") == 2 ]] && grep -qx KEYMAP=us /etc/vconsole.conf'
check "print service" 'lpstat -r | grep -q running'
check "network printers (mDNS)" 'systemctl is-active avahi-daemon && grep -q mdns_minimal /etc/nsswitch.conf'
check "virtual camera for Android phones" 'test -e /dev/video10'
check "binder for Android apps" 'modprobe binder_linux; mkdir -p /run/b; mount -t binder binder /run/b || test -e /dev/binder || grep -qw binder /proc/filesystems'
check "sleep uses deep mode" 'systemd-analyze cat-config systemd/sleep.conf | grep -q MemorySleepMode=deep'
check "iPhone screen tools" 'cd /opt/phoneuse && python3 -c "import phoneuse.cli" && command -v uxplay && command -v tether'
check "Wine, Steam, scrcpy, KDE Connect" 'pacman -Q wine steam scrcpy kdeconnect'
printf '[Autologin]\nUser=tester\nSession=dynos\n' > /etc/sddm.conf.d/99-test.conf; systemctl restart sddm
wait_for 'pgrep -u tester Hyprland' 120; wait_for 'pgrep -u tester -f "qs -p /usr/share/dynos/shell"' 120; sleep 20
check "user session: Hyprland" 'pgrep -u tester Hyprland'
check "user session: DynoShell" 'pgrep -u tester "quickshell|qs"'
check "user session: iPhone connector" 'pgrep -u tester tetherd'
check "user session: no Android connector without a phone" '! pgrep -u tester kdeconnectd'
check "user session: and it comes when somebody looks for phones" 'runuser -u tester -- env XDG_RUNTIME_DIR=/run/user/$(id -u tester) DBUS_SESSION_BUS_ADDRESS=unix:path=/run/user/$(id -u tester)/bus timeout 20 kdeconnect-cli --list-available; pgrep -u tester kdeconnectd'
check "user session: lock before sleep" 'pgrep -u tester hypridle'
check "user session: the desktop of dynOS" 'pgrep -u tester -f "qs -p /usr/share/dynos/shell"'
test_t2 tester
check "screen sharing portal" 'systemctl --user -M tester@ start xdg-desktop-portal.service && systemctl --user -M tester@ is-active xdg-desktop-portal.service'
[[ $V == full ]] && check "Touch ID for the account and sudo" 'grep -qx T2_TOUCHID_BIND_USER=tester /etc/kait2en/t2-touchid.conf && grep -qE "^auth.*pam_fprintd.so max-tries=2 timeout=10" /etc/pam.d/sudo'
[[ $V == full ]] && check "Touch ID and the password at once for permissions" 'grep -q "^-auth.*sufficient.*pam_dynos_touch.so" /etc/pam.d/polkit-1 && ldd /usr/lib/security/pam_dynos_touch.so && ! ldd /usr/lib/security/pam_dynos_touch.so | grep "not found"'
check "dynOS wallpaper" '[[ $(ls /usr/share/backgrounds/dynos/*.jpg | wc -l) == 38 ]] && grep -q newton-prism /home/tester/.config/dynoshell/settings.json'
check "D-Bus names of the services" 'for s in org.bluez org.freedesktop.Avahi org.freedesktop.timesync1 org.freedesktop.nm-dispatcher; do systemctl cat dbus-$s.service >/dev/null || exit 1; done'
photo tester 2-installed
x=/run/user/$(id -u tester); w=$(find "$x" -maxdepth 1 -name "wayland-[0-9]" -printf "%f\n" | head -1)
# Notices and permissions belong to the shell: no program of another desktop for either, and polkit reaches the window of dynOS.
there() { runuser -u tester -- env XDG_RUNTIME_DIR="$x" HYPRLAND_INSTANCE_SIGNATURE="$(ls -t "$x/hypr" | head -1)" hyprctl layers | grep -q dynos-permission; }; export -f there; export x
check "notices: only the island" '! pgrep -u tester "mako|dunst" && runuser -u tester -- env XDG_RUNTIME_DIR=$x DBUS_SESSION_BUS_ADDRESS=unix:path=$x/bus notify-send Newton && runuser -u tester -- env XDG_RUNTIME_DIR=$x qs -c dynoshell ipc call notices list | grep -q Newton'
runuser -u tester -- env XDG_RUNTIME_DIR="$x" DBUS_SESSION_BUS_ADDRESS="unix:path=$x/bus" systemd-run --user --quiet --wait --collect pkexec true & asker=$!     # as a program that the person there started
wait_for there 10; check "a permission is asked for by the desktop" there; photo tester 3-permission; pkill -u tester pkexec || pkill pkexec; wait "$asker"; sleep 2; check "and nobody asks any more when the app is gone" '! there'
runuser -u tester -- env XDG_RUNTIME_DIR="$x" WAYLAND_DISPLAY="$w" USER=tester timeout 45 hyprlock > "$r/hyprlock.log" 2>&1 || true    # photographed from outside by QEMU
cp /home/tester/.local/state/dynos/*.log "$r/" 2>/dev/null
save_logs installed
(( failed == 0 )) && touch "$r/installed.passed"
