#!/usr/bin/env python3
"""Menentukan di mana DynOS boleh dipasang. Hanya menghitung, tidak menulis apa pun.

Partisi milik Apple, partisi EFI, dan jenis yang tidak dikenal selalu dilindungi.
Yang ditawarkan hanya partisi data Windows/Linux dan ruang kosong yang berurutan.
"""
import json
import subprocess
import sys

GIB = 1024 ** 3
MINIMAL = 40 * GIB
APPLE = "-11AA-AA11-00306543ECAC"
ESP = "C12A7328-F81F-11D2-BA4B-00A0C93EC93B"
BOLEH = {
    "EBD0A0A2-B9E5-4433-87C0-68B6B72699C7",  # data Windows, exFAT
    "DE94BBA4-06D1-4D40-A16A-BFD50179D6AC",  # pemulihan Windows
    "E3C9E316-0B5C-4DB8-817D-F92DF00215AE",  # cadangan Microsoft
    "0FC63DAF-8483-4772-8E79-3D69D8477DE4",  # data Linux
    "4F68BCE3-E8CD-4DB1-96E7-FBCAF984B709",  # root Linux x86-64
}


def boleh_dihapus(p, i):
    # Installer bisa berjalan dari SSD yang sama: jangan tawarkan partisi yang sedang dipakai.
    if any(i.get("mountpoints") or []) or i.get("label") == "DYNOSBOOT":
        return False
    jenis = p.get("type", "").upper()
    if jenis.endswith(APPLE):
        return False
    if jenis == ESP:
        return p.get("name") == "DYNOS-EFI"  # hanya partisi EFI buatan DynOS sendiri
    return jenis in BOLEH


def pilihan(tabel, info=None, minimal=MINIMAL):
    """tabel: keluaran `sfdisk --json`. info: {node: {"label", "fstype", "mountpoints"}}."""
    info = info or {}
    t = tabel["partitiontable"]
    if t.get("label") != "gpt":
        return []
    sektor = t.get("sectorsize", 512)
    mib = 1024 ** 2 // sektor
    ruas, kini, posisi = [], [], t["firstlba"]
    for p in sorted(t.get("partitions", []), key=lambda x: x["start"]):
        if p["start"] - posisi >= mib:
            kini.append({"start": posisi, "end": p["start"] - 1, "node": None})
        akhir = p["start"] + p["size"] - 1
        if boleh_dihapus(p, info.get(p["node"], {})):
            kini.append({"start": p["start"], "end": akhir, "node": p["node"]})
        else:
            ruas.append(kini)
            kini = []
        posisi = max(posisi, akhir + 1)
    if t["lastlba"] - posisi + 1 >= mib:
        kini.append({"start": posisi, "end": t["lastlba"], "node": None})
    ruas.append(kini)

    def nama(b):
        if b["node"] is None:
            return "ruang kosong"
        i = info.get(b["node"], {})
        return "%s (%s)" % (i.get("label") or "tanpa nama", i.get("fstype") or "format tidak dikenal")

    hasil = []
    for r in ruas:
        for bagian in ([r] if len(r) > 1 else []) + [[b] for b in r]:
            mulai = -(-bagian[0]["start"] // mib) * mib
            akhir = (bagian[-1]["end"] + 1) // mib * mib - 1
            ukuran = (akhir - mulai + 1) * sektor
            if ukuran < minimal:
                continue
            hasil.append({
                "id": "%s:%d:%d" % (t["device"], mulai, akhir),
                "disk": t["device"], "sektor": sektor, "mulai": mulai, "akhir": akhir,
                "ukuran": ukuran,
                "hapus": [b["node"] for b in bagian if b["node"]],
                "isi": [nama(b) for b in bagian if b["node"]],
            })
    return hasil


def _json(*perintah):
    return json.loads(subprocess.run(perintah, check=True, capture_output=True, text=True).stdout)


def baca():
    """Semua pilihan di disk internal komputer ini, kecuali media tempat DynOS live berjalan."""
    hasil = []
    kolom = "NAME,PATH,TYPE,LABEL,FSTYPE,MOUNTPOINTS,RM,HOTPLUG,RO"
    for d in _json("lsblk", "--json", "-o", kolom)["blockdevices"]:
        anak = d.get("children") or []
        if d["type"] != "disk" or d["rm"] or d["hotplug"] or d["ro"] or any(d.get("mountpoints") or []) or d["name"].startswith(("zram", "loop")):
            continue
        try:
            tabel = _json("sfdisk", "--json", d["path"])
        except subprocess.CalledProcessError:
            continue
        hasil += pilihan(tabel, {x["path"]: x for x in anak})
    return hasil


def main(argumen):
    if argumen == ["daftar"]:
        print(json.dumps(baca(), indent=1))
    elif len(argumen) == 2 and argumen[0] == "cek":
        for p in baca():
            if p["id"] == argumen[1]:
                print(p["disk"], p["sektor"], p["mulai"], p["akhir"], *p["hapus"])
                return 0
        print("Pilihan ini sudah tidak ada di disk.", file=sys.stderr)
        return 1
    elif len(argumen) == 3 and argumen[0] == "cari":
        for p in _json("sfdisk", "--json", argumen[1])["partitiontable"]["partitions"]:
            if p["start"] == int(argumen[2]):
                print(p["node"])
                return 0
        return 1
    else:
        print("Pakai: ruang.py daftar | cek ID | cari DISK SEKTOR", file=sys.stderr)
        return 2
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
