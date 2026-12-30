# Dipakai live.sh dan terpasang.sh, dijalankan sebagai root di dalam mesin virtual.
gagal=0; h=/run/uji/hasil; V=$(. /etc/dynos-release; echo "$VARIAN")
uji_t2() {  # pengguna. Mesin virtual mengaku MacBookPro15,4, jadi pilihan menurut model ikut teruji.
    cek "internet dan DNS" 'getent hosts archlinux.org'
    cek "jaringan hanya diurus NetworkManager" 'systemctl is-active NetworkManager && ! systemctl is-active systemd-networkd && ! systemctl is-active systemd-resolved'
    cek "tidak ada pertanyaan saat menyala" '[[ $(systemctl is-enabled systemd-firstboot.service) == masked ]]'
    cek "tanda sesi grafis siap" "systemctl --user -M $1@ is-active graphical-session.target"
    [[ $V == fitur ]] || return 0
    cek "setelan speaker MacBookPro15,4 terpilih" 'cmp /usr/share/t2-dsp/pipewire/15_4.conf /etc/pipewire/pipewire.conf.d/51-t2-dsp.conf'
    cek "Touch Bar aktif untuk akun ini" "id -nG $1 | grep -qw kait2en-touchbar && systemctl --global is-enabled kait2en-touchbar.service"
    cek "layar kunci tidak menahan sandi" '! grep -v "^#" /etc/pam.d/hyprlock | grep -q pam_fprintd'
}
cek() { if timeout 60 bash -c "$2" >/dev/null 2>&1; then echo "OK     $1"; else echo "GAGAL  $1"; gagal=$((gagal+1)); fi; }
tunggu() { for ((i = 0; i < $2; i++)); do bash -c "$1" >/dev/null 2>&1 && return 0; sleep 1; done; return 1; }
foto() {  # pengguna, nama: tangkapan layar sesi grafisnya
    local x; x=/run/user/$(id -u "$1")
    runuser -u "$1" -- env XDG_RUNTIME_DIR="$x" WAYLAND_DISPLAY="$(find "$x" -maxdepth 1 -name 'wayland-[0-9]' -printf '%f\n' | head -1)" grim "/tmp/$2.png" && cp "/tmp/$2.png" "$h/"
}
catat() {
    journalctl -b --no-pager > "$h/$1-journal.txt"; systemctl --failed --no-pager --plain > "$h/$1-gagal.txt"
    echo "INFO   layanan gagal: $(systemctl --failed --no-legend --plain | awk '{print $1}' | tr '\n' ' ')"
}
