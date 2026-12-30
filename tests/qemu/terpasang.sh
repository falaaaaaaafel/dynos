. /run/uji/umum.sh
echo "INFO   $(. /etc/os-release; echo "$PRETTY_NAME"), kernel $(uname -r)"
tunggu 'systemctl is-active sddm' 60
tunggu 'pgrep -u sddm -f sddm-greeter' 60; sleep 10
cek "layar masuk (SDDM) tampil" 'systemctl is-active sddm && pgrep -u sddm -f sddm-greeter && pgrep -u sddm weston'
cek "layar masuk memakai tema DynOS" '! journalctl -b --no-pager | grep -E "sddm-greeter.*(Main.qml:[0-9]+|[Ff]allback|not installed)"'
cek "akun dibuat" 'id uji | grep -q wheel'
cek "akun live dan sudo tanpa sandi dibuang" '! id liveuser && ! test -e /etc/sudoers.d/99-dynos-live && visudo -c'
cek "root terkunci" 'passwd -S root | grep -qE "^root L"'
cek "sandi akun benar" 'printf "rahasia1\n" | runuser -u uji -- sudo -S -k -p "" true'
cek "installer tidak tertinggal" '! test -e /usr/share/applications/dynos-installer.desktop'
cek "installer di SSD tetap utuh" 'mkdir -p /run/x && mount -o ro /dev/nvme0n1p3 /run/x && test -s /run/x/dynos.iso; r=$?; umount /run/x; exit $r'
cek "firmware terbawa" 'test -s "/usr/lib/firmware/brcm/brcmfmac4377b3-pcie.apple,formosa.bin"'
cek "zona waktu dan bahasa" 'readlink /etc/localtime | grep -q Jakarta && grep -qx LANG=en_US.UTF-8 /etc/locale.conf && [[ $(LC_ALL=en_US.UTF-8 locale charmap 2>&1) == UTF-8 && $(locale -a | grep -ciE "^(en_US|id_ID)") == 2 ]] && grep -qx KEYMAP=us /etc/vconsole.conf'
cek "layanan cetak" 'lpstat -r | grep -q running'
cek "printer jaringan (mDNS)" 'systemctl is-active avahi-daemon && grep -q mdns_minimal /etc/nsswitch.conf'
cek "kamera virtual HP Android" 'test -e /dev/video10'
cek "binder untuk aplikasi Android" 'modprobe binder_linux; mkdir -p /run/b; mount -t binder binder /run/b || test -e /dev/binder || grep -qw binder /proc/filesystems'
cek "sleep memakai mode deep" 'systemd-analyze cat-config systemd/sleep.conf | grep -q MemorySleepMode=deep'
cek "alat layar iPhone" 'cd /opt/phoneuse && python3 -c "import phoneuse.cli" && command -v uxplay && command -v tether'
cek "Wine, Steam, scrcpy, KDE Connect" 'pacman -Q wine steam scrcpy kdeconnect'
printf '[Autologin]\nUser=uji\nSession=dynos\n' > /etc/sddm.conf.d/99-uji.conf; systemctl restart sddm
tunggu 'pgrep -u uji Hyprland' 120; tunggu 'pgrep -u uji -f dynos-pusat' 120; sleep 20
cek "sesi pengguna: Hyprland" 'pgrep -u uji Hyprland'
cek "sesi pengguna: DynoShell" 'pgrep -u uji "quickshell|qs"'
cek "sesi pengguna: penghubung iPhone" 'pgrep -u uji tetherd'
cek "sesi pengguna: penghubung Android" 'pgrep -u uji kdeconnectd'
cek "sesi pengguna: kunci sebelum tidur" 'pgrep -u uji hypridle'
cek "DynOS Hub terbuka" 'pgrep -u uji -f dynos-pusat'
uji_t2 uji
cek "portal berbagi layar" 'systemctl --user -M uji@ start xdg-desktop-portal.service && systemctl --user -M uji@ is-active xdg-desktop-portal.service'
[[ $V == fitur ]] && cek "Touch ID untuk akun dan sudo" 'grep -qx T2_TOUCHID_BIND_USER=uji /etc/kait2en/t2-touchid.conf && grep -qE "^auth.*pam_fprintd.so max-tries=2 timeout=10" /etc/pam.d/sudo'
cek "wallpaper DynOS" '[[ $(ls /usr/share/backgrounds/dynos/*.jpg | wc -l) == 28 ]] && grep -q bukit-petang /home/uji/.config/dynoshell/settings.json'
cek "nama D-Bus layanan" 'for s in org.bluez org.freedesktop.Avahi org.freedesktop.timesync1 org.freedesktop.nm-dispatcher; do systemctl cat dbus-$s.service >/dev/null || exit 1; done'
foto uji 2-terpasang
pkill -u uji -f dynos-pusat; sleep 3; foto uji 3-desktop
x=/run/user/$(id -u uji); w=$(find "$x" -maxdepth 1 -name "wayland-[0-9]" -printf "%f\n" | head -1)
runuser -u uji -- env XDG_RUNTIME_DIR="$x" WAYLAND_DISPLAY="$w" USER=uji timeout 45 hyprlock > "$h/hyprlock.log" 2>&1 || true    # difoto dari luar oleh QEMU
cp /home/uji/.local/state/dynos/*.log "$h/" 2>/dev/null
catat terpasang
(( gagal == 0 )) && touch "$h/terpasang.lulus"
