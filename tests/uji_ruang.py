"""Uji aturan pemilihan ruang, memakai tata letak disk MacBookPro15,4 (sektor 4096)."""
import os
import sys
import unittest

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.join(os.path.dirname(__file__), "../profile/airootfs/usr/local/lib/dynos"))
import ruang  # noqa: E402

G = 10 ** 9 // 4096
EFI, APFS = ruang.ESP, "7C3457EF-0000-11AA-AA11-00306543ECAC"
DATA, LINUX = "EBD0A0A2-B9E5-4433-87C0-68B6B72699C7", "0FC63DAF-8483-4772-8E79-3D69D8477DE4"


def disk(*isi, akhir=251):
    bagian, pos = [], 6
    for n, (jenis, gb, nama) in enumerate(isi, 1):
        if jenis:
            bagian.append({"node": "/dev/nvme0n1p%d" % n, "start": pos, "size": int(gb * G), "type": jenis, "name": nama})
        pos += int(gb * G)
    return {"partitiontable": {"label": "gpt", "device": "/dev/nvme0n1", "sectorsize": 4096,
                               "firstlba": 6, "lastlba": akhir * G, "partitions": bagian}}


class Ruang(unittest.TestCase):
    mac = [(EFI, .3146, "EFI"), (APFS, 134.7, ""), (DATA, 16, "UNTITLED")]

    def test_sekarang(self):
        """100 GB kosong setelah UNTITLED: tawarkan gabungannya dan ruang kosongnya saja."""
        p = ruang.pilihan(disk(*self.mac))
        self.assertEqual([x["hapus"] for x in p], [["/dev/nvme0n1p3"], []])
        self.assertTrue(99 < p[1]["ukuran"] / 1e9 < 101 and 115 < p[0]["ukuran"] / 1e9 < 117)

    def test_apple_dan_efi_tidak_pernah_ditawarkan(self):
        for tambahan in ([], [(DATA, 100, "WINDOWS")], [(LINUX, 60, "x"), (APFS, 30, "")]):
            for x in ruang.pilihan(disk(*self.mac, *tambahan)):
                self.assertFalse({"/dev/nvme0n1p1", "/dev/nvme0n1p2"} & set(x["hapus"]))
                self.assertGreater(x["mulai"], int(135 * G))

    def test_tidak_menyeberangi_partisi_terlindung(self):
        p = ruang.pilihan(disk((EFI, .3, "EFI"), (DATA, 45, "A"), (APFS, 100, ""), (DATA, 50, "B")))
        self.assertEqual([x["hapus"] for x in p], [["/dev/nvme0n1p2"], ["/dev/nvme0n1p4"], ["/dev/nvme0n1p4"], []])

    def test_jenis_asing_dilindungi(self):
        asing = "AAAAAAAA-1111-2222-3333-444444444444"
        self.assertEqual(ruang.pilihan(disk(*self.mac, (asing, 99.5, "?"), akhir=251)), [])

    def test_efi_dynos_boleh_diganti_saat_pasang_ulang(self):
        p = ruang.pilihan(disk(*self.mac, (EFI, .5, "DYNOS-EFI"), (LINUX, 99, "DYNOS")))
        self.assertIn(["/dev/nvme0n1p3", "/dev/nvme0n1p4", "/dev/nvme0n1p5"], [x["hapus"] for x in p])

    def test_rata_1mib_dan_terlalu_kecil(self):
        for x in ruang.pilihan(disk(*self.mac)):
            self.assertEqual((x["mulai"] % 256, (x["akhir"] + 1) % 256), (0, 0))
        self.assertEqual(ruang.pilihan(disk(*self.mac, akhir=170)), [])

    def test_installer_di_ssd_tidak_menghapus_dirinya(self):
        """dynos.iso ada di UNTITLED yang sedang terpasang, bootloader di DYNOSBOOT."""
        t = disk(*self.mac, (DATA, 1, "DYNOSBOOT"))
        info = {"/dev/nvme0n1p3": {"label": "UNTITLED", "fstype": "exfat", "mountpoints": ["/run/archiso/img_dev"]},
                "/dev/nvme0n1p4": {"label": "DYNOSBOOT", "fstype": "vfat", "mountpoints": [None]}}
        p = ruang.pilihan(t, info)
        self.assertEqual([x["hapus"] for x in p], [[]])
        self.assertTrue(98 < p[0]["ukuran"] / 1e9 < 100)

    def test_mbr_ditolak(self):
        t = disk(*self.mac)
        t["partitiontable"]["label"] = "dos"
        self.assertEqual(ruang.pilihan(t), [])


if __name__ == "__main__":
    unittest.main()
