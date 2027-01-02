#!/usr/bin/env python3
"""The towns of the world for dynos-place, which tells where this computer is by name and asks nobody for it: /usr/share/dynos/towns.
The data is that of GeoNames (https://www.geonames.org), CC BY 4.0. Without an argument it is fetched.
usage: python3 -I build/make-towns.py [FOLDER with cities500.zip, admin1CodesASCII.txt, admin2Codes.txt and dumps of countries, ID.zip]

All of it is in squares of two degrees, each one compressed by itself, so that only those around a place have to be read:
"towns1", then 90 × 180 pairs of numbers (where it begins, how long it is), then the squares. A square is a line of the regions in it, and one
line for each town: name, number of its region, hundredths of a degree from the corner of the square to the north and to the east, people."""
import io
import math
import pathlib
import struct
import sys
import tempfile
import urllib.request
import zipfile
import zlib

FROM = "https://download.geonames.org/export/dump/"
COUNTRIES = ["ID"]                       # where the list of towns has wide gaps: of these the seats of districts and the villages too
OUT = pathlib.Path(__file__).resolve().parents[1] / "profile/airootfs/usr/share/dynos/towns"
LEFT_OUT = {"PPLX", "PPLH", "PPLW", "PPLQ", "PPLCH", "STLMT"}      # quarters of a town, and what is no more


def main():
    at = pathlib.Path(sys.argv[1] if len(sys.argv) > 1 else tempfile.mkdtemp())
    for name in ["cities500.zip", "admin1CodesASCII.txt", "admin2Codes.txt"] + [c + ".zip" for c in COUNTRIES]:
        if not (at / name).exists():
            urllib.request.urlretrieve(FROM + name, at / name)
    regions = {}
    for name in ("admin1CodesASCII.txt", "admin2Codes.txt"):
        for line in (at / name).read_text("utf-8").splitlines():
            code, words = line.split("\t")[:2]
            regions[code] = words.strip()

    def rows(name):
        with zipfile.ZipFile(at / name).open(name.replace(".zip", ".txt")) as file:
            for line in io.TextIOWrapper(file, "utf-8"):
                f = line.rstrip("\n").split("\t")
                yield f[1].strip(), float(f[4]), float(f[5]), f[7], f[8], f[10], f[11], int(f[14] or 0)

    near, kept = {}, []

    def keep(row, least):
        """Unless one that is kept already lies nearer than that, in kilometres."""
        name, latitude, longitude = row[:3]
        across = max(0.01, math.cos(math.radians(latitude)))
        y, x, wide = math.floor(latitude * 10), math.floor(longitude * 10), math.ceil(least / 11.1 / across)
        for j in range(y - math.ceil(least / 11.1), y + math.ceil(least / 11.1) + 1):
            for i in range(x - wide, x + wide + 1):
                for other in near.get((j, i), ()):
                    if math.hypot(other[1] - latitude, (other[2] - longitude) * across) * 111.2 < least:
                        return
        near.setdefault((y, x), []).append(row)
        kept.append(row)

    towns = [row for row in rows("cities500.zip") if row[3] not in LEFT_OUT and "\t" not in row[0]]
    towns.sort(key=lambda row: (not row[3].startswith("PPLA") and row[3] != "PPLC", -row[7]))
    for row in towns:
        keep(row, 0 if row[3].startswith("PPLA") or row[3] == "PPLC" or row[7] >= 5000 else 4)
    for country in COUNTRIES:
        more = [row for row in rows(country + ".zip") if row[3].startswith("PPL") and row[3] not in LEFT_OUT or row[3] == "ADM3"]
        for kinds, least in (({"PPLA2", "PPLA3"}, 2), ({"ADM3"}, 5), ({"PPLA4", "PPL", "PPLL"}, 8)):
            for row in sorted((row for row in more if row[3] in kinds), key=lambda row: -row[7]):
                name = row[0].removeprefix("Kecamatan ").removeprefix("District of ")
                keep((name, *row[1:]), least)

    squares = {}
    for name, latitude, longitude, kind, country, one, two, people in kept:
        down, across = min(89, int((latitude + 90) // 2)), int((longitude + 180) // 2) % 180
        words = [regions.get(f"{country}.{one}.{two}", ""), regions.get(f"{country}.{one}", "")]
        region = ", ".join(dict.fromkeys(w for w in words if w and w != name))
        squares.setdefault((down, across), []).append((region, name, round((latitude + 90 - 2 * down) * 100), round((longitude + 180 - 2 * across) * 100), people))
    index, body = [(0, 0)] * (90 * 180), bytearray()
    for (down, across), some in sorted(squares.items()):
        known = list(dict.fromkeys(row[0] for row in sorted(some)))
        number = {region: n for n, region in enumerate(known)}
        lines = ["\t".join(known)] + [f"{name}\t{number[region]}\t{north}\t{east}\t{people or ''}" for region, name, north, east, people in sorted(some)]
        packed = zlib.compress("\n".join(lines).encode(), 9)
        index[down * 180 + across] = len(body), len(packed)
        body += packed
    OUT.write_bytes(b"towns1" + b"".join(struct.pack("<II", *one) for one in index) + body)
    print(f"{len(kept)} towns, {OUT.stat().st_size / 1e6:.2f} MB")


main()
