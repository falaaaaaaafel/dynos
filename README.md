# DynOS 0.2

Linux untuk MacBookPro15,4 (13", 2019, chip T2) dengan desktop [DynoShell](https://github.com/falaaaaaaafel/dynoshell). macOS tetap ada; DynOS memakai ruang kosong di sebelahnya.

**Status:** belum pernah dinyalakan di Mac asli. Uji mesin virtual tidak bisa memeriksa Wi-Fi, Bluetooth, Touch ID, Touch Bar, suara, kamera, dan sleep, jadi coba dulu tanpa memasang.

| Varian | Kernel | Untuk apa |
|---|---|---|
| `fitur` | Arch + driver [KaiT2en](https://github.com/kaiT2en/KaiT2en-Arch) | Touch ID, Touch Bar kustom, trackpad presisi, DSP suara |
| `aman` | [t2linux](https://wiki.t2linux.org) | Cadangan yang lebih matang, tanpa Touch ID |

## 1. Bangun
Di GitHub: **Actions > Bangun ISO DynOS > Run workflow**. Setiap ISO diuji dulu di mesin virtual: menyala, dipasang ke tiruan disk Mac ini, lalu dinyalakan dari hasil pasangnya. Yang lulus muncul di **Releases**.

Di komputer Arch: `sudo build/build-iso.sh fitur`. Cek cepat tanpa membangun: `bash tests/cek.sh`

## 2. Siapkan Mac (tanpa USB)
1. Pastikan sidik jari sudah terdaftar di macOS. Linux tidak bisa mendaftarkannya.
2. Unduh semua file satu rilis ke Downloads, lalu klik dua kali `mac/siapkan-installer.command`. Ini menyimpan ISO dan firmware di partisi exFAT, dan membuat partisi kecil `DYNOSBOOT` di ruang kosong. Tidak ada partisi yang dihapus.
3. Nyalakan ulang sambil menahan Command-R. Buka **Utilities > Startup Security Utility** dan pilih **No Security**. Ini menurunkan keamanan boot Mac.

Lebih suka USB? Pakai `mac/tulis-usb.command`, dan izinkan juga **booting from external media**.

## 3. Coba dulu
Tahan **Option** saat menyalakan, lalu pilih **Pasang DynOS** atau **EFI Boot**. Buka terminal (Super + Return) dan jalankan `dynos-cek`, lalu coba suara, mikrofon, dan tutup layar 10 menit. Kalau ada yang penting gagal, jangan memasang; coba varian `aman`.

## 4. Pasang
Buka **Pasang DynOS**: pilih tempat, buat akun, pasang. Partisi macOS, EFI, dan partisi yang dipakai installer tidak pernah ditawarkan.

Setelah DynOS berjalan baik, `dynos.iso` di partisi exFAT boleh dihapus. Selama masih ada, installer bisa dipakai lagi untuk memasang ulang.

Setelah dipasang, menu Option berisi dua entri DynOS: sistemnya dan installernya. Kalau keduanya bernama **EFI Boot**, pilih salah satu; kalau yang terbuka installer, nyalakan ulang dan pilih yang lain. Mac tetap menyala ke macOS bila Option tidak ditahan.

## Setelah terpasang
**Pusat DynOS** terbuka sendiri saat login pertama: iPhone, akun Apple, HP Android, aplikasi, printer. Beberapa langkah tetap harus dilakukan di HP, misalnya menyetujui pasangan Bluetooth.

- Tombol Touch Bar (varian fitur): `~/.config/kait2en-touchbar/keys.toml`
- Gestur trackpad: Settings > Mouse & Touchpad

## Batas yang tidak bisa diatasi
- Aplikasi iOS tetap berjalan di iPhone dan tampil di jendela DynOS. Selama jendela itu terbuka, mouse dan keyboard Bluetooth laptop berhenti.
- iCloud lewat browser; kalender, kontak, dan mail lewat Thunderbird. iCloud Keychain dan Handoff tidak tersedia. Sandi memakai Bitwarden.
- Aplikasi Mac dengan tampilan grafis belum bisa dijalankan.
- Video berhak cipta bisa tampil hitam di layar iPhone.

## Risiko
- Repo driver T2 tidak menandatangani paketnya, dan disk tidak dienkripsi.
- DynoShell dan KaiT2en-Arch baru dibuat Desember 2026. Phone Use masih alpha.
- Tether, UxPlay, dan Phone Use dibangun khusus untuk ISO, jadi tidak ikut diperbarui oleh `pacman`.
- Setelan DSP yang salah dapat merusak speaker. Mulai dari volume rendah.
- Touch ID bisa berhenti setelah mati paksa, sampai Anda login sekali di macOS.
