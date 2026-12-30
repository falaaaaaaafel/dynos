#!/usr/bin/env bash
# Pemeriksaan tanpa membangun ISO: sintaks, aturan disk, konfigurasi, dan ketersediaan paket.
# Butuh: bash, curl, jq, ruby, python3. Jalan di macOS dan Linux, kurang dari satu menit.
set -u
cd -- "$(dirname -- "$0")/.." || exit 1
t=$(mktemp -d); trap 'rm -rf "${t:?}"' EXIT
gagal=0; salah() { echo "GAGAL  $*"; gagal=$((gagal+1)); }; ok() { echo "OK     $*"; }
ambil() {  # API GitHub membatasi permintaan tanpa identitas, jadi token Actions dipakai bila ada, hanya untuk alamat itu
    local h=(); [[ $1 == https://api.github.com/* && -n ${GH_TOKEN:-} ]] && h=(-H "Authorization: Bearer $GH_TOKEN")
    curl -fsSL --retry 2 -m 45 -A curl ${h[@]+"${h[@]}"} "$1"
}

# 1. Sintaks dan aturan disk
n=0; while read -r f; do bash -n "$f" && n=$((n+1)) || salah "sintaks $f"; done \
    < <(grep -rlE '^#!.*bash$' build tests profile mac; ls paket/*/PKGBUILD tests/qemu/*.sh); ok "$n skrip bash bersintaks benar"
n=0; while read -r f; do python3 -c 'import ast,sys; ast.parse(open(sys.argv[1],encoding="utf-8").read())' "$f" && n=$((n+1)) || salah "sintaks $f"; done \
    < <(grep -rlE '^#!.*python3$' profile; echo tests/uji_ruang.py); ok "$n skrip Python bersintaks benar"
ruby -ryaml -e 'YAML.load(File.read(ARGV[0])) or exit 1' .github/workflows/build-iso.yml && jq -e . profile/airootfs/etc/firefox/policies/policies.json >/dev/null && ok "YAML dan JSON valid" || salah "YAML/JSON"
python3 -B tests/uji_ruang.py >"$t/ruang" 2>&1 && ok "aturan disk: $(grep -oE 'Ran [0-9]+' "$t/ruang" | cut -d' ' -f2) uji lolos" || { salah "aturan disk"; cat "$t/ruang"; }

# 2. Data repo, diambil bersamaan
R=https://geo.mirror.pkgbuild.com
for x in core extra multilib; do ( ambil "$R/$x/os/x86_64/$x.db" | tar -tzf - | sed -n 's#/$##p' > "$t/$x" ) & done
( ambil "https://api.github.com/repos/kaiT2en/KaiT2en-Arch/git/trees/gh-pages?recursive=1" | jq -r '.tree[].path' | sed -nE 's#^x86_64/(.*)-(x86_64|any)\.pkg\.tar\.zst$#\1#p' > "$t/kait2en" ) &
( ambil https://api.github.com/repos/NoaHimesaka1873/arch-mact2-mirror/releases/tags/release | jq -r '.assets[].name' | sed -nE 's#-(x86_64|any)\.pkg\.tar\.zst$##p' > "$t/mact2" ) &
c=$(sed -n 's/^ARCHISO_T2=//p' build/build-iso.sh); v=$(sed -n 's/^DYNOSHELL=//p' build/build-iso.sh)
( ambil "https://raw.githubusercontent.com/t2linux/archiso-t2/$c/archiso/grub/grub.cfg" > "$t/grub" ) &
( ambil "https://raw.githubusercontent.com/falaaaaaaafel/dynoshell/$v/scripts/install.sh" > "$t/ds" ) &
( ambil "https://raw.githubusercontent.com/falaaaaaaafel/dynoshell/$v/components/data/ConfigSchema.js" > "$t/skema" ) &
# Sumber paket lokal: cukup dipastikan alamatnya ada.
for f in paket/*/PKGBUILD; do ( bash -c '. "$1"; for s in "${source[@]}"; do s=${s##*::}; case $s in git+*) u=${s#git+}; echo "${u%%#*}/commit/${u##*commit=}";; *) echo "$s";; esac; done' _ "$f" |
    while read -r u; do curl -sfIL -m 30 -A curl -o /dev/null "$u" && echo "ada $u" || echo "HILANG $u"; done > "$t/src-$(basename "$(dirname "$f")")" ) & done
wait
for x in core extra multilib kait2en mact2 grub ds skema; do [[ -s $t/$x ]] || salah "tidak bisa mengambil data: $x"; done
if grep -h HILANG "$t"/src-*; then salah "sumber paket lokal"; else ok "$(cat "$t"/src-* | wc -l | tr -d ' ') sumber paket lokal tersedia"; fi

# 3. Setiap paket harus ada di repo yang dipakai variannya
nama() { sed -E 's/-[^-]+-[^-]+$//' "$@" | sort -u; }
ls paket > "$t/lokal"
for varian in fitur aman; do
    [[ $varian == fitur ]] && t2=kait2en || t2=mact2
    { nama "$t"/{core,extra,multilib,$t2}; cat "$t/lokal"; } | sort -u > "$t/ada"
    grep -hvE '^\s*(#|$)' profile/paket-umum.txt "profile/paket-$varian.txt" | sort > "$t/semua"; sort -u "$t/semua" > "$t/minta"
    hilang=$(comm -13 "$t/ada" "$t/minta" | tr '\n' ' '); ganda=$(uniq -d "$t/semua" | tr '\n' ' ')
    [[ -z ${hilang// } ]] && ok "varian $varian: $(wc -l < "$t/minta" | tr -d ' ') paket ada semua" || salah "varian $varian, tidak ditemukan: $hilang"
    [[ -z ${ganda// } ]] || salah "varian $varian, tertulis dua kali: $ganda"
done
for d in $(bash -c 'for f in paket/*/PKGBUILD; do ( . "$f"; printf "%s\n" "${depends[@]}" "${makedepends[@]}" ); done' | sort -u); do
    grep -qx "$d" "$t/ada" || case $d in ncurses|glib2|openssl|wayland|dbus|git|cmake) ;; *) salah "ketergantungan paket lokal tidak ada: $d";; esac; done

# 4. Berkas yang saling merujuk
A=profile/airootfs
while read -r p; do case $p in *dynoshell*) continue;; esac; [[ -e $A${p%/} ]] || salah "profiledef merujuk file yang tidak ada: $p"
done < <(grep -oE '\["/[^"]+"\]' profile/profiledef.sh | tr -d '[]"')
for f in "$A"/usr/local/bin/*; do grep -q "\"${f#"$A"}\"" profile/profiledef.sh || salah "belum diberi izin jalan: ${f#"$A"}"; done
[[ -f $A/etc/systemd/user/dynos-session.target ]] || salah "dynos-session.target tidak ada"
for s in pacman-init dynos-live dynos-firmware; do [[ -f $A/etc/systemd/system/$s.service ]] || salah "layanan tidak ada: $s"; done
grep -rhoE '/usr/local/(lib/dynos|bin)/[a-z0-9.-]+' "$A" | sort -u | while read -r p; do [[ -e $A$p ]] || echo "$p"; done > "$t/rujuk"
[[ -s $t/rujuk ]] && salah "dirujuk tetapi tidak ada: $(tr '\n' ' ' < "$t/rujuk")" || ok "semua berkas yang dirujuk ada"
grep -q 'vmlinuz-linux-t2' "$t/grub" || salah "grub.cfg hulu berubah"
for o in --yes --hyprland-config --no-autostart --mako; do grep -q -- "$o)" "$t/ds" || salah "DynoShell tidak mengenal $o"; done
for k in $(grep -oE '"(lock|idle|power)[A-Za-z]+": ' "$A/usr/local/bin/dynos-session" | tr -d '": '); do grep -q "k: \"$k\"" "$t/skema" || salah "setelan DynoShell tidak dikenal: $k"; done
ok "sumber luar dan setelan DynoShell cocok"
echo; [[ $gagal == 0 ]] && echo "Semua lolos." || echo "$gagal masalah."; exit $((gagal>0))
